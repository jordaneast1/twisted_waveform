/*
 The eurorack breadboard: the full panel's 14 knobs (two CD4051 multiplexers),
 7 CV jacks and 5 buttons, but no 74HC595s. Instead there are three single
 LEDs, each through 330 ohm to ground, and an SSD1306 128x64 I2C OLED.

   LED                Seed pin
   Morph green        10 (D9)
   Morph red          11 (D10)
   Mod osc (orange)   14 (D13)

   OLED (Adafruit 326, I2C1, address 0x3C or 0x3D, probed at start)
   SCL                12 (D11)
   SDA                13 (D12)

 Every other pin is as in panel_full.cpp.

 Build with: make PANEL=eurorack
 Add KNOB_DEBUG=1 to print the mux readings over USB serial.
*/
#include "panel.h"
#include "dev/oled_ssd130x.h"
#include "hid/disp/oled_display.h"

using namespace daisy;
using shared::SharedDSP;

namespace
{
// --- pins ------------------------------------------------------------------

// Jacks, each scaled to 0..3.3 V before it reaches the Seed.
enum Jack
{
    JACK_PRIN_CV,
    JACK_PRIN_FM, // DC path, for memory scanning. Also feeds audio in left.
    JACK_MORPH_CV,
    JACK_WARP_CV,
    JACK_MOD_CV,
    JACK_MOD_FM, // DC path, for memory scanning. Also feeds audio in right.
    JACK_MOD_INDEX_CV,
    JACK_LAST
};
const Pin kJackPins[JACK_LAST] = {seed::D15,
                                  seed::D16,
                                  seed::D17,
                                  seed::D18,
                                  seed::D19,
                                  seed::D20,
                                  seed::D21};

const int kNumMuxes             = 2;
const int kMuxInputs            = 8;
const Pin kMuxPins[kNumMuxes]   = {seed::D24, seed::D25};
const Pin kMuxSelectPins[3]     = {seed::D6, seed::D7, seed::D8};

// In the order of SharedDSP::Button.
const Pin kButtonPins[SharedDSP::BUTTON_LAST] = {seed::D1,  // green table
                                                 seed::D2,  // red table
                                                 seed::D3,  // range
                                                 seed::D4,  // shape
                                                 seed::D5}; // mod type

// Single LEDs, each on its own pin.
enum Led
{
    LED_MORPH_GREEN,
    LED_MORPH_RED,
    LED_MOD_OSC,
    LED_LAST
};
const Pin kLedPins[LED_LAST] = {seed::D9, seed::D10, seed::D13};

// The OLED's I2C address is one of these, depending on its address jumper.
const uint8_t kOledAddresses[] = {0x3C, 0x3D};

// DAC channel ONE is D23. Amplify its 0..3.3 V by 2.6 for the original's 8.6 V.

// --- calibration -------------------------------------------------------------

// What's on a CV jack when its ADC pin reads 0 V and 3.3 V. Swap these if your
// input stage inverts, and trim them for 1 V/oct tracking.
const float kCvVoltsAtZero = -5.f;
const float kCvVoltsAtFull = 5.f;

// Width of the dead spot at the middle of bipolar knobs, as a fraction of their
// travel, so that "off" is easy to find.
const float kCentreDeadZone = 0.02f;

// Smoothing per audio block. Knobs heavily, or ADC noise becomes pitch noise.
const float kKnobSmoothing = 0.005f;
const float kJackSmoothing = 0.2f;

// --- knobs -------------------------------------------------------------------

struct Knob
{
    float SharedDSP::Controls::*target;
    bool                        bipolar;
};

// [mux][input]
const Knob kKnobs[kNumMuxes][kMuxInputs] = {
    {
        {&SharedDSP::Controls::prin_coarse, false},
        {&SharedDSP::Controls::prin_fine, true},
        {&SharedDSP::Controls::prin_fm, false},
        {&SharedDSP::Controls::prin_cv_amt, true},
        {&SharedDSP::Controls::morph, false},
        {&SharedDSP::Controls::morph_amt, true},
        {&SharedDSP::Controls::warp, false},
        {&SharedDSP::Controls::warp_amt, true},
    },
    {
        {&SharedDSP::Controls::mod_coarse, false},
        {&SharedDSP::Controls::mod_fine, true},
        {&SharedDSP::Controls::mod_fm, false},
        {&SharedDSP::Controls::mod_cv_amt, true},
        {&SharedDSP::Controls::mod_index, false},
        {&SharedDSP::Controls::mod_index_amt, true},
        {nullptr, false}, // spare
        {nullptr, false}, // spare
    },
};

// --- state -------------------------------------------------------------------

DaisySeed*       seed_hw;
Switch           buttons[SharedDSP::BUTTON_LAST];
GPIO             leds[LED_LAST];

using Oled = OledDisplay<SSD130xI2c128x64Driver>;
Oled oled;

float knob_smooth[kNumMuxes][kMuxInputs];
float jack_smooth[JACK_LAST];

/** Turns a 0..1 pot into -1..1 with a dead spot in the middle. */
float Bipolar(float x)
{
    x = 2.f * x - 1.f;
    if(x > kCentreDeadZone)
        return (x - kCentreDeadZone) / (1.f - kCentreDeadZone);
    if(x < -kCentreDeadZone)
        return (x + kCentreDeadZone) / (1.f - kCentreDeadZone);
    return 0.f;
}

float ReadJack(int j)
{
    return kCvVoltsAtZero
           + (kCvVoltsAtFull - kCvVoltsAtZero) * seed_hw->adc.GetFloat(j);
}

float ReadKnob(int m, int i)
{
    return seed_hw->adc.GetMuxFloat(JACK_LAST + m, i);
}

/** Dims LEDs that are only ever written on or off. Each carries forward what it
    was short-changed last time, so the average works out right. */
float led_error[LED_LAST];

void SetLed(int idx, float brightness)
{
    // Too dim to dither without visible flicker.
    if(brightness < 0.03f)
        brightness = 0.f;

    float&     e  = led_error[idx];
    const bool on = (e += brightness) >= 1.f;
    if(on)
        e -= 1.f;
    leds[idx].Write(on);
}

/** Says hello on the OLED, once. The I2C transport sends one byte per
    transaction, so a full refresh blocks for tens of milliseconds: never
    redraw it from the main loop while audio matters. */
void InitOled()
{
    Oled::Config cfg;
    I2CHandle::Config& i2c_config = cfg.driver_config.transport_config.i2c_config;
    i2c_config.speed = I2CHandle::Config::Speed::I2C_400KHZ;

    // Probe for the address with a display-off command.
    I2CHandle probe;
    probe.Init(i2c_config);
    uint8_t address = kOledAddresses[0];
    for(uint8_t a : kOledAddresses)
    {
        uint8_t cmd[2] = {0x00, 0xAE};
        if(probe.TransmitBlocking(a, cmd, 2, 10) == I2CHandle::Result::OK)
        {
            address = a;
            break;
        }
    }
    cfg.driver_config.transport_config.i2c_address = address;

    oled.Init(cfg);
    oled.Fill(false);
    oled.DrawRect(0, 0, 127, 63, true);
    oled.SetCursor(6, 8);
    oled.WriteString("TWIST", Font_11x18, true);
    oled.SetCursor(6, 36);
    oled.WriteString("OLED OK", Font_7x10, true);
    oled.Update();
}

/** Lamps that follow a signal are smoothed, like VCV's setBrightnessSmooth. */
struct SmoothLamp
{
    float value = 0.f;
    float Process(float x)
    {
        value = x > value ? x : value + 0.015f * (x - value);
        return value;
    }
};
SmoothLamp morph_green, morph_red, mod_osc_green, mod_osc_red;
} // namespace

namespace panel
{
void Init(DaisySeed& hw)
{
    seed_hw = &hw;

    for(int i = 0; i < SharedDSP::BUTTON_LAST; i++)
        buttons[i].Init(kButtonPins[i]);

    for(int i = 0; i < LED_LAST; i++)
        leds[i].Init(kLedPins[i], GPIO::Mode::OUTPUT);

    InitOled();

    DacHandle::Config dac_config;
    dac_config.target_samplerate = 0;
    dac_config.chn               = DacHandle::Channel::ONE;
    dac_config.mode              = DacHandle::Mode::POLLING;
    dac_config.bitdepth          = DacHandle::BitDepth::BITS_12;
    dac_config.buff_state        = DacHandle::BufferState::ENABLED;
    hw.dac.Init(dac_config);

    // The muxes come last so that converting the jacks first gives them time
    // to settle after they switch. They share select lines, which libDaisy
    // allows as long as every mux is set to the same number of inputs.
    AdcChannelConfig adc_config[JACK_LAST + kNumMuxes];
    for(int j = 0; j < JACK_LAST; j++)
        adc_config[j].InitSingle(kJackPins[j]);
    for(int m = 0; m < kNumMuxes; m++)
        adc_config[JACK_LAST + m].InitMux(kMuxPins[m],
                                          kMuxInputs,
                                          kMuxSelectPins[0],
                                          kMuxSelectPins[1],
                                          kMuxSelectPins[2]);
    hw.adc.Init(adc_config, JACK_LAST + kNumMuxes);
    hw.adc.Start();

#ifdef KNOB_DEBUG
    hw.StartLog(false);
#endif

    // Start from real positions instead of gliding up from zero.
    System::Delay(50);
    for(int j = 0; j < JACK_LAST; j++)
        jack_smooth[j] = ReadJack(j);
    for(int m = 0; m < kNumMuxes; m++)
        for(int i = 0; i < kMuxInputs; i++)
            knob_smooth[m][i] = ReadKnob(m, i);
}

void ReadControls(SharedDSP& dsp, SharedDSP::Controls& c)
{
    for(int i = 0; i < SharedDSP::BUTTON_LAST; i++)
    {
        buttons[i].Debounce();
        if(buttons[i].RisingEdge())
            dsp.Press((SharedDSP::Button)i);
    }

    for(int m = 0; m < kNumMuxes; m++)
    {
        for(int i = 0; i < kMuxInputs; i++)
        {
            const Knob& k = kKnobs[m][i];
            if(!k.target)
                continue;
            float& v = knob_smooth[m][i];
            v += kKnobSmoothing * (ReadKnob(m, i) - v);
            c.*k.target = k.bipolar ? Bipolar(v) : v;
        }
    }

    for(int j = 0; j < JACK_LAST; j++)
        jack_smooth[j] += kJackSmoothing * (ReadJack(j) - jack_smooth[j]);

    c.prin_cv      = jack_smooth[JACK_PRIN_CV];
    c.prin_fm_cv   = jack_smooth[JACK_PRIN_FM];
    c.morph_cv     = jack_smooth[JACK_MORPH_CV];
    c.warp_cv      = jack_smooth[JACK_WARP_CV];
    c.mod_cv       = jack_smooth[JACK_MOD_CV];
    c.mod_fm_cv    = jack_smooth[JACK_MOD_FM];
    c.mod_index_cv = jack_smooth[JACK_MOD_INDEX_CV];
}

void WriteModCv(float cv)
{
    seed_hw->dac.WriteValue(DacHandle::Channel::ONE, (uint16_t)(cv * 4095.f));
}

void UpdateLights(const SharedDSP& dsp)
{
    const SharedDSP::Lights l = dsp.GetLights();

    SetLed(LED_MORPH_GREEN, morph_green.Process(l.morph_green));
    SetLed(LED_MORPH_RED, morph_red.Process(l.morph_red));

    // One orange LED for the modulation oscillator: lit on either side of zero.
    const float mod_g = mod_osc_green.Process(l.mod_osc_green);
    const float mod_r = mod_osc_red.Process(l.mod_osc_red);
    SetLed(LED_MOD_OSC, mod_g > mod_r ? mod_g : mod_r);
}

#ifdef KNOB_DEBUG
void PrintKnobs()
{
    static uint32_t last = 0;
    const uint32_t  now  = System::GetNow();
    if(now - last < 250)
        return;
    last = now;

    for(int m = 0; m < kNumMuxes; m++)
    {
        int mv[kMuxInputs];
        for(int i = 0; i < kMuxInputs; i++)
            mv[i] = (int)(ReadKnob(m, i) * 3300.f + 0.5f);
        seed_hw->PrintLine(
            "mux%d: X0 %4d X1 %4d X2 %4d X3 %4d X4 %4d X5 %4d X6 %4d X7 %4d",
            m, mv[0], mv[1], mv[2], mv[3], mv[4], mv[5], mv[6], mv[7]);
    }
}
#endif
} // namespace panel

/*
 The whole instrument: 14 knobs, 7 CV jacks, 5 buttons and 31 LEDs.

 The Seed has far fewer pins than that, so the knobs go through two CD4051
 multiplexers and the LEDs through four chained 74HC595 shift registers. Every
 pin is listed here, and README.md has the same wiring as tables.
*/
#include "panel.h"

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

// In the order of ShiftRegister595::Pins: latch, clock, data.
const Pin    kLedPins[ShiftRegister595::NUM_PINS] = {seed::D9, seed::D10, seed::D11};
const size_t kNumLedRegisters                     = 4;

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
ShiftRegister595 leds;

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
float led_error[kNumLedRegisters * 8];

void SetLed(int idx, float brightness)
{
    // Too dim to dither without visible flicker.
    if(brightness < 0.03f)
        brightness = 0.f;

    float&     e  = led_error[idx];
    const bool on = (e += brightness) >= 1.f;
    if(on)
        e -= 1.f;
    leds.Set(idx, on);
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

    Pin led_pins[ShiftRegister595::NUM_PINS];
    for(int i = 0; i < ShiftRegister595::NUM_PINS; i++)
        led_pins[i] = kLedPins[i];
    leds.Init(led_pins, kNumLedRegisters);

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

    // Registers 1 and 2: the table ladder, then 3 and 4: everything else.
    for(int i = 0; i < SharedDSP::kNumTables; i++)
    {
        SetLed(i, l.table_green[i]);
        SetLed(8 + i, l.table_red[i]);
    }

    SetLed(16, morph_green.Process(l.morph_green));
    SetLed(17, morph_red.Process(l.morph_red));
    SetLed(18, l.mod_morph);
    SetLed(19, l.mod_warp);
    SetLed(20, l.mod_pitch);
    SetLed(21, l.memskew_green);
    SetLed(22, l.memskew_red);
    SetLed(23, l.range_track);

    SetLed(24, l.range_high);
    SetLed(25, l.range_low);
    SetLed(26, l.shape_saw);
    SetLed(27, l.shape_rect);
    SetLed(28, l.shape_tri);
    SetLed(29, mod_osc_green.Process(l.mod_osc_green));
    SetLed(30, mod_osc_red.Process(l.mod_osc_red));

    leds.Write();
}
} // namespace panel

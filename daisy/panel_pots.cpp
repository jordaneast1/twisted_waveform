/*
 A second breadboard: seven knobs and the five buttons, no multiplexers.

 The knobs go straight to seven ADC pins. Everything else (the fine tunes,
 the CV amounts and the CV jacks) stays at its default, so the
 instrument plays as if those knobs were parked and nothing was patched.

   Knob             Seed pin
   Principal freq   22 (D15)
   Morph            23 (D16)
   Warp             24 (D17)
   Mod freq         25 (D18)
   Mod index        26 (D19)
   Principal FM     27 (D20)   FM depth, or memory skew
   Mod FM           28 (D21)   FM depth, or memory skew

 Each knob: middle leg to its pin, one outer leg to 3V3A (pin 21), the other
 to ground. The buttons are wired as for the full panel: D1..D5 to ground.

 Build with: make PANEL=pots
*/
#include "panel.h"

using namespace daisy;
using shared::SharedDSP;

namespace
{
struct Knob
{
    Pin                         pin;
    float SharedDSP::Controls::*target;
};

const Knob kKnobs[] = {
    {seed::D15, &SharedDSP::Controls::prin_coarse},
    {seed::D16, &SharedDSP::Controls::morph},
    {seed::D17, &SharedDSP::Controls::warp},
    {seed::D18, &SharedDSP::Controls::mod_coarse},
    {seed::D19, &SharedDSP::Controls::mod_index},
    {seed::D20, &SharedDSP::Controls::prin_fm},
    {seed::D21, &SharedDSP::Controls::mod_fm},
};
const int kNumKnobs = sizeof(kKnobs) / sizeof(kKnobs[0]);

// In the order of SharedDSP::Button.
const Pin kButtonPins[SharedDSP::BUTTON_LAST] = {seed::D1,  // green table
                                                 seed::D2,  // red table
                                                 seed::D3,  // range
                                                 seed::D4,  // shape
                                                 seed::D5}; // mod type

// Smoothing per audio block, as on the full panel.
const float kKnobSmoothing = 0.005f;

DaisySeed* seed_hw;
Switch     buttons[SharedDSP::BUTTON_LAST];
float      knob_smooth[kNumKnobs];
uint32_t   led_until = 0;
} // namespace

namespace panel
{
void Init(DaisySeed& hw)
{
    seed_hw = &hw;

    for(int i = 0; i < SharedDSP::BUTTON_LAST; i++)
        buttons[i].Init(kButtonPins[i]);

    AdcChannelConfig adc_config[kNumKnobs];
    for(int k = 0; k < kNumKnobs; k++)
        adc_config[k].InitSingle(kKnobs[k].pin);
    hw.adc.Init(adc_config, kNumKnobs);
    hw.adc.Start();

    // Start from real positions instead of gliding up from zero.
    System::Delay(50);
    for(int k = 0; k < kNumKnobs; k++)
        knob_smooth[k] = hw.adc.GetFloat(k);
}

void ReadControls(SharedDSP& dsp, SharedDSP::Controls& c)
{
    for(int i = 0; i < SharedDSP::BUTTON_LAST; i++)
    {
        buttons[i].Debounce();
        if(buttons[i].RisingEdge())
        {
            dsp.Press((SharedDSP::Button)i);
            led_until = System::GetNow() + 80;
        }
    }

    for(int k = 0; k < kNumKnobs; k++)
    {
        float& v = knob_smooth[k];
        v += kKnobSmoothing * (seed_hw->adc.GetFloat(k) - v);
        c.*kKnobs[k].target = v;
    }
}

// No DAC output on this breadboard. The modulation oscillator is still on the
// right audio output.
void WriteModCv(float) {}

// No LED chips. The Seed's own LED blinks once for each button press.
void UpdateLights(const SharedDSP&)
{
    seed_hw->SetLed(System::GetNow() < led_until);
}
} // namespace panel

/*
 The template's breadboard: one knob, one button and the onboard LED.

 That isn't enough controls for the whole instrument at once, so the knob works
 on one parameter at a time. See breadboard_ui.h for how to drive it.
*/
#include "panel.h"
#include "breadboard_ui.h"

using namespace daisy;

namespace
{
const Pin kKnobPin   = seed::D21;
const Pin kButtonPin = seed::D28;

DaisySeed*   seed_hw;
Switch       button;
BreadboardUi ui;
} // namespace

namespace panel
{
void Init(DaisySeed& hw)
{
    seed_hw = &hw;
    button.Init(kButtonPin);

    AdcChannelConfig adc_config;
    adc_config.InitSingle(kKnobPin);
    hw.adc.Init(&adc_config, 1);
    hw.adc.Start();
}

void ReadControls(shared::SharedDSP& dsp, shared::SharedDSP::Controls& c)
{
    button.Debounce();
    ui.Update(System::GetNow(),
              seed_hw->adc.GetFloat(0),
              button.Pressed(),
              dsp,
              c);
}

// No DAC output on the breadboard. The modulation oscillator is still on the
// right audio output.
void WriteModCv(float) {}

void UpdateLights(const shared::SharedDSP&)
{
    seed_hw->SetLed(ui.Led(System::GetNow()));
}
} // namespace panel

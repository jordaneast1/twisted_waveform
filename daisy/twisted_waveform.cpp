#include "daisy_seed.h"
#include "SharedDSP.h"
#include "panel.h"

using namespace daisy;
using shared::SharedDSP;

// Anti-aliasing, which is a right-click menu in VCV. The original instrument
// aliases freely and that's part of its sound, so off is the authentic setting.
// The other choices are AA_ADAA and AA_ADAA_OS4.
const int kAaMode = bdsp::Voice259::AA_OFF;

// Tone controls in dB, -12 to 12, which are the same right-click menu in VCV.
// Boosting a timbre that's already loud will clip the codec.
const float kEqLow       = 0.f; // below 120 Hz
const float kEqMid       = 0.f; // around 800 Hz
const float kEqHigh      = 0.f; // above 5 kHz
const float kOutputLevel = 0.f;

// Volts on an FM jack that drive the codec's input to full scale.
const float kAudioInVolts = 5.f;

// How long to wait after a button press before saving to flash, so that
// stepping through the tables is one write rather than eight.
const uint32_t kSaveDelayMs = 2000;

const uint32_t kLightPeriodUs = 500;

DaisySeed hardware;

// Panels without a screen or a knob printout link to these instead.
namespace panel
{
__attribute__((weak)) void WatchOutput(float) {}
__attribute__((weak)) void UpdateScreen(const SharedDSP&) {}
#ifdef KNOB_DEBUG
__attribute__((weak)) void PrintKnobs() {}
#endif
} // namespace panel

// All of the DSP lives in ../shared, so the VCV Rack module can run the same
// instrument. Everything in this directory is Daisy front panel.
SharedDSP           dsp;
SharedDSP::Controls controls;

// The button modes, kept in the Seed's external flash like a VCV patch file.
PersistentStorage<SharedDSP::State> storage(hardware.qspi);

/*
 Audio in   left: principal FM          right: modulation FM
 Audio out  left: principal oscillator  right: modulation oscillator
*/
void AudioCallback(AudioHandle::InputBuffer  in,
                   AudioHandle::OutputBuffer out,
                   size_t                    size)
{
    panel::ReadControls(dsp, controls);

    // The codec can't pass DC, but scanning a memory bank needs it. So a side
    // that's scanning uses the panel's reading, and one doing FM uses the codec.
    SharedDSP::Controls c             = controls;
    const bool          prin_scanning = dsp.RedIsMemory();
    const bool          mod_scanning  = dsp.GreenIsMemory();

    SharedDSP::Outputs o = {0.f, 0.f, 0.f};
    for(size_t i = 0; i < size; i++)
    {
        if(!prin_scanning)
            c.prin_fm_cv = in[0][i] * kAudioInVolts;
        if(!mod_scanning)
            c.mod_fm_cv = in[1][i] * kAudioInVolts;

        o         = dsp.Process(c);
        out[0][i] = o.principal;
        out[1][i] = o.mod_audio;
        panel::WatchOutput(o.principal);
    }

    panel::WriteModCv(o.mod_cv);
}

int main(void)
{
    hardware.Configure();
    hardware.Init(true); // 480 MHz
    hardware.SetAudioBlockSize(4);

    storage.Init(SharedDSP::State());

    SharedDSP::State state = storage.GetSettings();
    state.aa_mode          = kAaMode;
    dsp.Init(hardware.AudioSampleRate());
    dsp.SetState(state);

    SharedDSP::Tone tone;
    tone.low   = kEqLow;
    tone.mid   = kEqMid;
    tone.high  = kEqHigh;
    tone.level = kOutputLevel;
    dsp.SetTone(tone);

    panel::Init(hardware);
    hardware.StartAudio(AudioCallback);

    SharedDSP::State latest     = dsp.GetState();
    uint32_t         changed_at = System::GetNow();
    uint32_t         lit_at     = System::GetUs();
    bool             unsaved    = false;

    for(;;)
    {
        if(System::GetUs() - lit_at >= kLightPeriodUs)
        {
            lit_at = System::GetUs();
            panel::UpdateLights(dsp);
        }
        panel::UpdateScreen(dsp);

#ifdef KNOB_DEBUG
        panel::PrintKnobs();
#endif

        const SharedDSP::State now = dsp.GetState();
        if(now != latest)
        {
            latest     = now;
            changed_at = System::GetNow();
            unsaved    = true;
        }
        if(unsaved && System::GetNow() - changed_at >= kSaveDelayMs)
        {
            // Only blocks this loop. The audio callback carries on through it.
            storage.GetSettings() = latest;
            storage.Save();
            unsaved = false;
        }
    }
}

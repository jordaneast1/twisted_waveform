#pragma once

#include "daisy_seed.h"
#include "SharedDSP.h"

/** The physical front panel.
 *
 *  Each panel_<name>.cpp implements these functions for one set of hardware,
 *  and the Makefile's PANEL variable picks which one is linked.
 */
namespace panel
{
/** Set up pins and the ADC. Called once, before audio starts. */
void Init(daisy::DaisySeed& hw);

/** Read the knobs, jacks and buttons. Called at the start of every audio
 *  block, so keep it quick.
 *
 *  prin_fm_cv and mod_fm_cv should be whatever is DC-coupled; main adds
 *  audio-rate FM from the codec itself. */
void ReadControls(shared::SharedDSP& dsp, shared::SharedDSP::Controls& c);

/** Send out the modulation oscillator's CV, 0..1. Called once per block. */
void WriteModCv(float cv);

/** Refresh the lamps. Called from the main loop about 2000 times a second, so
 *  a panel can dim its LEDs by toggling them here. */
void UpdateLights(const shared::SharedDSP& dsp);

/** Every sample of the principal output, from the audio callback. For a panel
 *  with an oscilloscope. A panel that doesn't define it gets an empty one. */
void WatchOutput(float principal);

/** Redraw the screen if it's due. Called on every pass of the main loop, so it
 *  mustn't block. A panel that doesn't define it gets an empty one. */
void UpdateScreen(const shared::SharedDSP& dsp);

#ifdef KNOB_DEBUG
/** Print the raw knob readings over USB serial, at most every 250 ms. Called
 *  from the main loop. A panel that doesn't define it gets an empty one. */
void PrintKnobs();
#endif
} // namespace panel

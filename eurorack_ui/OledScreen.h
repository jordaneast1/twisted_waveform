#pragma once

#include "Scope.h"
#include "SharedDSP.h"
#include "hid/disp/display.h"

namespace eurorack
{
/** Everything the OLED shows. */
struct ScreenInput
{
    shared::SharedDSP::Controls controls; /**< knobs, and jacks in volts */
    shared::SharedDSP::State    state;    /**< the button modes */
    Scope::Frame                scope;    /**< the principal output */
};

/** How often to redraw. Sending a frame over 400 kHz I2C takes about 24 ms. */
constexpr int kFramesPerSecond = 25;

/** Draws one whole frame of the eurorack panel's OLED, a 128x64 SSD1306 mounted
 *  upright.
 *
 *  The VCV module passes in an emulated display. OneBitGraphicsDisplay is the
 *  base class of libDaisy's own OledDisplay too, so the firmware can call this
 *  with the real one. Keep rack.hpp and daisy_seed.h out of this directory.
 *
 *  The caller sends the frame to the glass afterwards, with Update(). */
void DrawScreen(daisy::OneBitGraphicsDisplay& oled, const ScreenInput& in);

} // namespace eurorack

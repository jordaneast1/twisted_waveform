#pragma once

#include "hid/disp/display.h"

namespace eurorack
{
/** Turns a landscape display on its end, for drawing in portrait. The module is
 *  mounted a quarter turn clockwise, so its left edge is at the top. */
class PortraitDisplay
: public daisy::OneBitGraphicsDisplayImpl<PortraitDisplay>
{
  public:
    explicit PortraitDisplay(daisy::OneBitGraphicsDisplay& oled) : oled_(oled)
    {
    }

    uint16_t Height() const override { return oled_.Width(); }
    uint16_t Width() const override { return oled_.Height(); }
    void     Fill(bool on) override { oled_.Fill(on); }
    void     DrawPixel(uint_fast8_t x, uint_fast8_t y, bool on) override
    {
        if(x < Width() && y < Height())
            oled_.DrawPixel(y, Width() - 1 - x, on);
    }
    void Update() override { oled_.Update(); }
    bool UpdateFinished() override { return oled_.UpdateFinished(); }

  private:
    daisy::OneBitGraphicsDisplay& oled_;
};

} // namespace eurorack

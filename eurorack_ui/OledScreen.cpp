#include "OledScreen.h"

#include <cstdio>
#include <cstring>

#include "PortraitDisplay.h"

using shared::SharedDSP;

/*
 64 x 128, from the top:

   0 ..  43  oscilloscope
  44         line
  45 ..  90  green side | red side: wavetable and mem skew
  91         line
  93 .. 127  mod shape | mod range | mod type
*/

namespace eurorack
{
namespace
{
const int kWidth = 64;

const int kScopeHeight = 44;
const int kSidesTop    = 45;
const int kModTop      = 93;
const int kModRow      = 11; // height of each of the three choices

/** Text with its middle at x. Every character is as wide as the font. */
void Centred(PortraitDisplay& d, int x, int y, const char* s, FontDef font, bool on = true)
{
    // The font's last column is blank, so it doesn't count.
    d.SetCursor(x - ((int)std::strlen(s) * font.FontWidth - 1) / 2, y);
    d.WriteString(s, font, on);
}

void DrawScope(PortraitDisplay& d, const Scope::Frame& f)
{
    // Scale each sweep to fill the height, because the timbres' levels differ by
    // 10 to 1. Anything quieter than the floor is drawn as quiet.
    float peak = 0.05f;
    for(int x = 0; x < Scope::kColumns; x++)
    {
        peak = f.hi[x] > peak ? f.hi[x] : peak;
        peak = -f.lo[x] > peak ? -f.lo[x] : peak;
    }

    const float mid = 0.5f * (kScopeHeight - 1);
    int last_top = 0, last_bottom = 0;
    for(int x = 0; x < Scope::kColumns; x++)
    {
        auto row = [mid, peak](float v) {
            return (int)(mid - mid * v / peak + 0.5f);
        };
        const int top = row(f.hi[x]), bottom = row(f.lo[x]);

        // Reach back to the column before, so that steep edges are joined up.
        int from = top, to = bottom;
        if(x > 0 && last_bottom < top)
            from = last_bottom + 1;
        if(x > 0 && last_top > bottom)
            to = last_top - 1;
        d.DrawLine(x, from, x, to, true);
        last_top    = top;
        last_bottom = bottom;
    }
}

/** One wavetable: which it is, and where its mem skew knob has it. */
void DrawSide(PortraitDisplay& d, int x, const char* name, int table, float skew)
{
    static const char* const kTables[SharedDSP::kNumTables]
        = {"1", "2", "3", "4", "5", "a", "b", "c"};
    const bool memory = table >= 5;

    Centred(d, x, kSidesTop + 2, name, Font_5x8);
    Centred(d, x, kSidesTop + 11, kTables[table], Font_11x18);
    Centred(d, x, kSidesTop + 30, "SKEW", Font_4x6);

    char value[8] = "OFF";
    if(memory)
        std::snprintf(value, sizeof(value), "%d%%", (int)(100.f * skew + 0.5f));
    Centred(d, x, kSidesTop + 37, value, Font_5x8);
}

/** Where the text of a mod choice goes: row 0 is the highest. */
int RowTop(int row)
{
    return kModTop + 1 + row * kModRow;
}

/** Any mix can be on. Each that is gets an outline. */
void DrawModType(PortraitDisplay& d, int mod_type)
{
    static const char* const kNames[3] = {"MORPH", "WARP", "PITCH"};
    for(int i = 0; i < 3; i++)
    {
        const int y = RowTop(i);
        Centred(d, 52, y + 2, kNames[i], Font_4x6);
        if(mod_type & (1 << i))
            d.DrawRect(41, y + 1, 63, y + 9, true);
    }
}

/** One of three. The one that's on is filled in. */
void DrawModRange(PortraitDisplay& d, int range)
{
    static const char* const kNames[SharedDSP::RANGE_LAST] = {"PITCH", "HIGH", "LOW"};
    for(int i = 0; i < SharedDSP::RANGE_LAST; i++)
    {
        const int  y  = RowTop(i);
        const bool on = i == range;
        if(on)
            d.DrawRect(19, y + 1, 39, y + 9, true, true);
        Centred(d, 29, y + 2, kNames[i], Font_4x6, !on);
    }
}

/** One of three, as symbols in a box. The one that's on is filled in. */
void DrawModShape(PortraitDisplay& d, int shape)
{
    d.DrawRect(0, kModTop, 17, 127, true);
    for(int i = 0; i < 3; i++)
    {
        const int  y  = RowTop(i);
        const bool on = i == shape;
        if(on)
            d.DrawRect(2, y + 1, 15, y + 9, true, true);

        const int l = 4, r = 13, hi = y + 2, lo = y + 8;
        switch(i)
        {
            case bdsp::Voice259::SHAPE_SAW:
                d.DrawLine(l, lo, r, hi, !on);
                d.DrawLine(r, hi, r, lo, !on);
                break;
            case bdsp::Voice259::SHAPE_RECT:
                d.DrawLine(l, lo, l, hi, !on);
                d.DrawLine(l, hi, l + 4, hi, !on);
                d.DrawLine(l + 4, hi, l + 4, lo, !on);
                d.DrawLine(l + 4, lo, r, lo, !on);
                d.DrawLine(r, lo, r, hi, !on);
                break;
            case bdsp::Voice259::SHAPE_TRI:
                d.DrawLine(l, lo, l + 4, hi, !on);
                d.DrawLine(l + 5, hi, r, lo, !on);
                break;
        }
    }
}
} // namespace

void DrawScreen(daisy::OneBitGraphicsDisplay& oled, const ScreenInput& in)
{
    PortraitDisplay d(oled);
    d.Fill(false);

    DrawScope(d, in.scope);
    d.DrawLine(0, 44, kWidth - 1, 44, true);

    // The modulation oscillator's FM knob scans green, and the principal's red.
    DrawSide(d, 15, "GREEN", in.state.green_table, in.controls.mod_fm);
    DrawSide(d, 48, "RED", in.state.red_table, in.controls.prin_fm);
    d.DrawLine(31, 44, 31, 91, true);
    d.DrawLine(0, 91, kWidth - 1, 91, true);

    DrawModShape(d, in.state.shape);
    DrawModRange(d, in.state.range);
    DrawModType(d, in.state.mod_type);
}

} // namespace eurorack

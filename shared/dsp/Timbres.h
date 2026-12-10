/*
Portable DSP for the 259e-style waveform generator. No rack.hpp here.
*/
#pragma once
#ifndef BDSP_TIMBRES_H
#define BDSP_TIMBRES_H

#include <cstdint>

namespace bdsp
{
/** The eight shaping tables behind timbres 2-5, green and red.

    The 259e feeds a sine into a table: out = table(amplitude * sine), where
    warp sets the amplitude. At full warp the sine sweeps the whole table, so a
    picture of one cycle is a picture of the table.

    Softube's 259e manual prints such pictures, for every timbre at warp 0 and
    at warp 10. These tables were solved from them: for each timbre, one curve
    that redraws both pictures, typically to within about a pixel of a trace
    that is 60 to 130 pixels tall. Two spots weren't visible because the picture
    crops them: the outermost peak of red 5 and the lowest dip of red 3. They're
    extrapolated.

    So they're close, but they are measurements and not the original ROM data.
    Detail finer than the pictures is lost, and which way round the sine drives
    each table (inaudible except in how green and red blend) is a guess.

    Each row is a series of Chebyshev coefficients, times 16384. That's only a
    compact way to store a smooth curve, at 1 KB for all eight in flash. It says
    nothing about how Buchla made them. A value of 1 is the peak of timbre 1 at
    full warp; some tables go louder, as they do in the pictures.
*/
static constexpr int   kTimbreCoeffs     = 57;
static constexpr float kTimbreCoeffScale = 1.0f / 16384.0f;
static constexpr int   kShapedTimbres    = 4; /**< 2, 3, 4 and 5 */

// clang-format off
static const int16_t kTimbreData[2][kShapedTimbres][kTimbreCoeffs] = {
  {
    { // green 2
        -348, -6433, -990, -4857, 145, 2566, 3322, -4195, 2831, -949, -4365, 2311,
        1792, 2280, -848, -3515, 252, 2187, 89, -1128, 73, 457, -109, -156,
        50, 15, 137, -78, -37, 95, -284, 207, 68, -12, -84, -18,
        121, -28, -89, -37, 138, -44, -72, -36, 159, -5, -47, -79,
        3, 58, -105, 126, 28, -17, -20, -50, -6,
    },
    { // green 3
        -495, -40, -2352, -27, 1590, -16, -2763, 9, 1618, 63, -1876, 30,
        2619, -30, -1856, 2, 1011, 1, -518, -13, 209, 28, -62, -35,
        -23, 16, 48, 6, -112, 7, 215, -8, -190, -21, 95, 13,
        -54, 16, 0, -4, 6, -15, 57, -1, -81, -38, 100, 48,
        35, -4, -103, -7, 13, 9, -30, 1, 23,
    },
    { // green 4
        -430, 2159, -1046, 1894, 570, 19, 3053, -740, 2511, 3902, -3899, -5136,
        1881, 2831, -719, -1264, 156, 516, -189, -153, 165, -19, -66, 104,
        68, 60, 15, -62, -82, -71, -137, 36, 225, 26, -254, -5,
        228, 1, -109, -64, 16, 50, 1, 57, 63, -115, -18, 83,
        0, 46, 31, -4, 15, -49, -79, 0, -54,
    },
    { // green 5
        -107, -5146, -605, -3771, 100, 3612, 28, -410, -12, -141, -61, -1717,
        -1, 3996, 57, -3682, 8, 1993, -111, -837, 47, 736, 100, -680,
        -91, 140, -66, 376, 202, -374, -92, -63, -106, 281, 136, -205,
        -8, 96, -107, -165, 74, 180, -14, -73, 22, -3, -20, -88,
        -20, 219, 37, -174, 12, 12, -51, 59, 51,
    },
  },
  {
    { // red 2
        -748, 21926, 5579, -4895, -3457, 916, 3091, -1873, -1842, -78, -285, 1165,
        872, -738, -369, 201, -122, 112, 109, -126, 39, 96, 36, 19,
        -27, 29, -41, -34, 38, 3, -21, 51, 15, -51, 29, -9,
        -60, 19, 24, -15, 4, 15, -19, 21, 28, -44, -44, -21,
        5, 23, 42, -33, -24, 9, -5, 68, 31,
    },
    { // red 3
        -722, -15884, -3478, -10059, 1241, 4169, -379, -2011, 174, 1015, -341, -584,
        48, 388, -228, -331, 178, 401, 107, -140, 91, 72, -90, -41,
        -16, -63, -123, -39, 76, 91, 57, 32, -41, -52, -136, -57,
        63, 96, 15, -59, 64, -17, 121, 139, -43, 28, -96, -60,
        -21, -94, -126, -124, -44, -53, -9, 34, 17,
    },
    { // red 4
        -524, 5066, 9185, 27, -404, 667, -358, -1179, 1076, 156, -474, 430,
        -459, -359, 512, 157, -375, -48, 239, 77, -173, -115, 140, 91,
        -103, -26, 12, -19, 25, 30, -54, -40, 78, 22, -45, 4,
        11, -7, -23, 21, 21, -9, -13, -6, -35, -7, 9, 13,
        47, -6, -56, -19, 8, 15, 45, -8, -1,
    },
    { // red 5
        -393, 12117, -3006, -3604, -3667, -1668, -2718, -1177, -834, -349, 103, -311,
        1061, 699, 1136, 944, 338, 307, -214, -469, -758, -516, -278, -213,
        12, 71, 192, 496, 703, 531, 111, -132, -239, -554, -704, -353,
        -43, 135, 180, 243, 276, 130, 33, -222, -164, -77, 54, 282,
        164, 88, -106, -90, 2, -30, 8, -50, -34,
    },
  },
};
// clang-format on

/** The tables above expanded into something quick to read. One copy is shared
    by every voice. */
class Timbres
{
  public:
    static constexpr int kIntervals = 512;

    struct Table
    {
        float w[kIntervals + 1];  /**< the curve over [-1, 1] */
        float f0[kIntervals + 1]; /**< its antiderivative, 0 at the middle */
    };

    /** Expands the tables on the first call, which is too slow for the audio
        thread. Voice259::Init() makes that call. */
    static const Table* Get(int timbre, bool red)
    {
        static const Timbres all;
        return &all.tables_[red ? 1 : 0][timbre];
    }

    /** \param x on [-1, 1] */
    static inline float W(const Table& t, float x)
    {
        int         i;
        const float f = Locate(x, i);
        return t.w[i] + f * (t.w[i + 1] - t.w[i]);
    }

    /** Exact antiderivative of W() as interpolated, which ADAA needs. */
    static inline float F0(const Table& t, float x)
    {
        int         i;
        const float f = Locate(x, i);
        return t.f0[i]
               + kStep * f * (t.w[i] + 0.5f * f * (t.w[i + 1] - t.w[i]));
    }

  private:
    static constexpr float kStep = 2.0f / (float)kIntervals;

    Timbres()
    {
        for(int bank = 0; bank < 2; ++bank)
            for(int t = 0; t < kShapedTimbres; ++t)
                Expand(kTimbreData[bank][t], tables_[bank][t]);
    }

    static void Expand(const int16_t* c, Table& out)
    {
        for(int i = 0; i <= kIntervals; ++i)
        {
            // Clenshaw's recurrence.
            const float x  = (float)i * kStep - 1.0f;
            float       b1 = 0.0f, b2 = 0.0f;
            for(int k = kTimbreCoeffs - 1; k > 0; --k)
            {
                const float b = 2.0f * x * b1 - b2
                                + (float)c[k] * kTimbreCoeffScale;
                b2 = b1;
                b1 = b;
            }
            out.w[i] = x * b1 - b2 + (float)c[0] * kTimbreCoeffScale;
        }

        // Trapezoids, outwards from the middle so precision is best there.
        const int mid = kIntervals / 2;
        out.f0[mid]   = 0.0f;
        for(int i = mid; i < kIntervals; ++i)
            out.f0[i + 1]
                = out.f0[i] + 0.5f * kStep * (out.w[i] + out.w[i + 1]);
        for(int i = mid; i > 0; --i)
            out.f0[i - 1]
                = out.f0[i] - 0.5f * kStep * (out.w[i] + out.w[i - 1]);
    }

    /** Splits a position into a whole interval and how far along it. */
    static inline float Locate(float x, int& i)
    {
        x = x < -1.0f ? -1.0f : (x > 1.0f ? 1.0f : x);

        const float u = (x + 1.0f) * (0.5f * (float)kIntervals);
        i             = (int)u;
        if(i > kIntervals - 1)
            i = kIntervals - 1;
        return u - (float)i;
    }

    Table tables_[2][kShapedTimbres];
};

} // namespace bdsp

#endif

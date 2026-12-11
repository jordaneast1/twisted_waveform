/*
Portable DSP for the 259e-style waveform generator. No rack.hpp here.
*/
#pragma once
#ifndef BDSP_EQ_H
#define BDSP_EQ_H

#include <cmath>

namespace bdsp
{
/** A low shelf, a mid peak, a high shelf and a level, for the output. A band
    at 0 dB is skipped, so with everything at 0 the signal passes unchanged. */
class Eq
{
  public:
    static constexpr float kLowHz  = 120.0f;
    static constexpr float kMidHz  = 800.0f;
    static constexpr float kHighHz = 5000.0f;

    void Init(float sample_rate)
    {
        sr_ = sample_rate;
        for(int i = 0; i < 3; ++i)
            bands_[i] = Band();
        level_ = 1.0f;
    }

    /** All in dB. Does some trigonometry, so not for every sample. */
    void Set(float low, float mid, float high, float level)
    {
        Shelf(bands_[0], kLowHz, low, 1.0f);
        Peak(bands_[1], kMidHz, mid);
        Shelf(bands_[2], kHighHz, high, -1.0f);
        level_ = Gain(level, 20.0f);
    }

    inline float Process(float x)
    {
        for(int i = 0; i < 3; ++i)
        {
            Band& b = bands_[i];
            if(!b.on)
                continue;
            const float y = b.b0 * x + b.z1;
            b.z1          = b.b1 * x - b.a1 * y + b.z2;
            b.z2          = b.b2 * x - b.a2 * y;
            x             = y;
        }
        return x * level_;
    }

  private:
    struct Band
    {
        bool  on = false;
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;
    };

    static float Gain(float db, float per) { return std::pow(10.0f, db / per); }

    /** Switches a band on or off. \return whether it needs coefficients */
    bool Enable(Band& b, float db)
    {
        const bool on = db != 0.0f;
        if(!on || !b.on)
            b.z1 = b.z2 = 0.0f;
        b.on = on;
        return on;
    }

    // Both from Robert Bristow-Johnson's Audio EQ Cookbook.

    /** \param dir 1 for a low shelf, -1 for a high one */
    void Shelf(Band& b, float hz, float db, float dir)
    {
        if(!Enable(b, db))
            return;
        const float A = Gain(db, 40.0f);
        const float w = 6.2831853f * hz / sr_;
        const float c = dir * std::sin(w + 1.5707963f); // cos(w)
        const float k = std::sin(w) * 1.4142136f * std::sqrt(A);
        const float p = A + 1.0f, m = A - 1.0f;
        const float g = 1.0f / (p + m * c + k);
        b.b0          = g * A * (p - m * c + k);
        b.b1          = g * 2.0f * dir * A * (m - p * c);
        b.b2          = g * A * (p - m * c - k);
        b.a1          = g * -2.0f * dir * (m + p * c);
        b.a2          = g * (p + m * c - k);
    }

    void Peak(Band& b, float hz, float db)
    {
        if(!Enable(b, db))
            return;
        const float A = Gain(db, 40.0f);
        const float w = 6.2831853f * hz / sr_;
        const float k = std::sin(w) * 0.7142857f; // Q = 0.7
        const float g = 1.0f / (1.0f + k / A);
        b.b0          = g * (1.0f + k * A);
        b.b1 = b.a1 = g * -2.0f * std::sin(w + 1.5707963f);
        b.b2        = g * (1.0f - k * A);
        b.a2        = g * (1.0f - k / A);
    }

    float sr_    = 48000.0f;
    float level_ = 1.0f;
    Band  bands_[3];
};

} // namespace bdsp

#endif

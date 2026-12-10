/*
Portable DSP for the Buchla 259e replica.

Nothing in shared/ may include rack.hpp — this layer is meant to compile
unchanged against DaisySP on Daisy hardware. Static storage only, float32,
no allocation in the audio path.
*/
#pragma once
#ifndef BDSP_HALFBAND_H
#define BDSP_HALFBAND_H

#include <cmath>

namespace bdsp
{
/** Modified Bessel function of the first kind, order zero.

    Series expansion, called only from Init() to build the Kaiser window —
    never from the audio path.
*/
inline float BesselI0(float x)
{
    float       sum  = 1.0f;
    float       term = 1.0f;
    const float half = x * 0.5f;
    for(int k = 1; k < 40; ++k)
    {
        const float r = half / static_cast<float>(k);
        term *= r * r;
        sum += term;
        if(term < 1.0e-12f * sum)
            break;
    }
    return sum;
}

/** 2x up/downsampling with a Kaiser-windowed halfband FIR.

    A halfband filter's impulse response is zero at every even offset from its
    centre tap. That splits it into two cheap polyphase branches — a pure delay
    and a short FIR — so only the FIR branch needs storing.

    The prototype is length 4M-1 with its centre tap at index 2M-1; h_[] holds
    the 2M non-zero even-indexed taps. Both branches have a group delay of
    M-0.5 base-rate samples, so a round trip through Upsample() then
    Downsample() delays the signal by exactly 2M-1 base-rate samples.

    Coefficients are designed in Init() rather than pasted from a table, so
    there is nothing to mistranscribe and M can be retuned freely: larger M
    buys stopband rejection and costs 2M multiply-accumulates per branch.
    M=8 is a comfortable desktop default; M=4 halves the cost and the latency
    for the Daisy build.
*/
template <int M>
class HalfBand2x
{
  public:
    static constexpr int kTaps  = 2 * M; /**< taps in the FIR branch */
    static constexpr int kDelay = M - 1; /**< pure-delay branch, in base samples */

    HalfBand2x() {}
    ~HalfBand2x() {}

    /** Designs the filter and clears its state.
        \param beta Kaiser shape parameter. ~8 gives roughly -80 dB stopband.
    */
    void Init(float beta = 8.0f)
    {
        Design(beta);
        Reset();
    }

    /** Clears the delay lines without redesigning the filter. */
    void Reset()
    {
        for(int i = 0; i < kTaps; ++i)
        {
            hist_[i]  = 0.0f;
            histE_[i] = 0.0f;
        }
        for(int i = 0; i <= M; ++i)
            histO_[i] = 0.0f;
        w_ = we_ = wo_ = 0;
    }

    /** Expands one base-rate sample into two upsampled samples.
        \param x   input sample
        \param out receives the two 2x-rate samples
    */
    inline void Upsample(float x, float out[2])
    {
        hist_[w_] = x;

        // Even phase: the FIR branch, doubled to make up for zero stuffing.
        float acc = 0.0f;
        for(int i = 0; i < kTaps; ++i)
        {
            int r = w_ - i;
            if(r < 0)
                r += kTaps;
            acc += h_[i] * hist_[r];
        }
        out[0] = 2.0f * acc;

        // Odd phase: the delay branch. The prototype's centre tap is 0.5 and
        // the zero-stuffing gain of 2 cancels it exactly, leaving a bare delay.
        int d = w_ - kDelay;
        if(d < 0)
            d += kTaps;
        out[1] = hist_[d];

        if(++w_ >= kTaps)
            w_ = 0;
    }

    /** Collapses two 2x-rate samples back down to one base-rate sample.
        This is the transpose of Upsample(), so the branch delays match by
        construction.
        \param in the two 2x-rate samples
    */
    inline float Downsample(const float in[2])
    {
        histE_[we_] = in[0];

        float acc = 0.0f;
        for(int i = 0; i < kTaps; ++i)
        {
            int r = we_ - i;
            if(r < 0)
                r += kTaps;
            acc += h_[i] * histE_[r];
        }
        if(++we_ >= kTaps)
            we_ = 0;

        // The odd-phase branch contributes the centre tap applied to the
        // sample written M calls ago.
        histO_[wo_] = in[1];
        int r       = wo_ - M;
        if(r < 0)
            r += (M + 1);
        const float odd = histO_[r];
        if(++wo_ > M)
            wo_ = 0;

        return acc + 0.5f * odd;
    }

  private:
    /** Windowed-sinc design of the even-indexed halfband taps. */
    void Design(float beta)
    {
        const float centre = static_cast<float>(2 * M - 1);
        const float i0beta = BesselI0(beta);
        const float pi     = 3.14159265358979323846f;

        float sum = 0.0f;
        for(int i = 0; i < kTaps; ++i)
        {
            // Offset of this tap from the centre of the length-4M-1 prototype.
            // Always odd, so the ideal halfband response is non-zero here.
            const float k = static_cast<float>(2 * i) - centre;

            const float ideal = std::sin(pi * k * 0.5f) / (pi * k);

            const float t   = k / centre;
            const float win = BesselI0(beta * std::sqrt(1.0f - t * t)) / i0beta;

            h_[i] = ideal * win;
            sum += h_[i];
        }

        // The even taps must sum to exactly 0.5 so that, with the 0.5 centre
        // tap, the prototype has unity DC gain. Windowing perturbs this, so
        // normalise rather than trusting the design to land there.
        const float norm = 0.5f / sum;
        for(int i = 0; i < kTaps; ++i)
            h_[i] *= norm;
    }

    float h_[kTaps];

    float hist_[kTaps]; /**< upsampler input history */
    float histE_[kTaps]; /**< downsampler even-phase history */
    float histO_[M + 1]; /**< downsampler odd-phase history */
    int   w_, we_, wo_;
};

/** 4x decimator: two halfband stages, 4fs -> 2fs -> fs.

    Pairs with generating the oscillator natively at the oversampled rate,
    which is the cheap way to run a waveshaper oversampled — you own the
    source, so there is nothing to interpolate and no upsampling filter is
    needed at all, only this decimator on the way out.

    Latency is (2M-1) + (2M-1)/2 samples at the base rate, since the first
    stage's delay is measured in 2fs samples.
*/
template <int M>
class Decimator4x
{
  public:
    void Init(float beta = 8.0f)
    {
        stage1_.Init(beta);
        stage2_.Init(beta);
    }

    void Reset()
    {
        stage1_.Reset();
        stage2_.Reset();
    }

    /** \param in four consecutive samples at 4x the base rate */
    inline float Process(const float in[4])
    {
        float mid[2];
        mid[0] = stage1_.Downsample(&in[0]);
        mid[1] = stage1_.Downsample(&in[2]);
        return stage2_.Downsample(mid);
    }

  private:
    HalfBand2x<M> stage1_; /**< 4fs -> 2fs, runs twice per output sample */
    HalfBand2x<M> stage2_; /**< 2fs -> fs */
};

} // namespace bdsp

#endif

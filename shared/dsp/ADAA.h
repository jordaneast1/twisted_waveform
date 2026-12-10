/*
Portable DSP for the Buchla 259e replica. No rack.hpp here — see HalfBand.h.
*/
#pragma once
#ifndef BDSP_ADAA_H
#define BDSP_ADAA_H

#include <cmath>

namespace bdsp
{
/** First-order antiderivative anti-aliasing for a memoryless nonlinearity.

    Applying a waveshaper sample by sample is really point-sampling a
    continuous-time function, and every corner it puts in the signal aliases
    straight back down the spectrum. Instead of the instantaneous value, take
    the *average* of W over the segment between consecutive input samples:

        y[n] = (F0(x[n]) - F0(x[n-1])) / (x[n] - x[n-1])

    where F0 is the first antiderivative of W. This is Eq. (9) of Parker,
    Zavalishin & Le Bivic, "Reducing the Aliasing of Nonlinear Waveshaping
    Using Continuous-Time Convolution", DAFx-16.

    The nonlinearity is supplied per call as an object with two const methods,
    `float W(float) const` and `float F0(float) const`, so a shaper whose
    coefficients change at runtime works as well as a fixed one. F0 must be
    scaled so that F0(0) = 0 — the same paper (Sec. 2.3) notes that this choice
    of integration constant is what keeps precision loss confined to the
    denominator.

    Two things worth knowing before using this:

    - ADAA1 is, at small signal, y[n] = (x[n] + x[n-1])/2 — a half-sample delay
      and a one-zero lowpass, |H| = |cos(w/2)|. That is -2 dB at 10 kHz and
      -11.7 dB at 20 kHz when run at 48 kHz, which is audible. Run it
      oversampled; at 4x the loss at 20 kHz falls to about -0.7 dB.
    - ADAA does not replace oversampling, it reduces how much you need. Per
      DAFx-16 Table 1 it buys roughly a factor of three.
*/
class ADAA1
{
  public:
    ADAA1() { Init(); }

    /** \param eps Below this input delta the quotient is abandoned for the
                   midpoint fallback. The default suits a shaper working in
                   volts on a +/-10 V signal; scale it with your signal range
                   (about 1e-4 of full scale).

        Getting eps wrong in either direction costs accuracy, and the failure
        is not symmetric. Too large and the O(dx^2) truncation error of the
        fallback shows; too small and catastrophic cancellation in the
        numerator dominates instead — measured at over 10x the error of the
        fallback for dx between 1e-5 and 1e-4 of full scale. Do not use
        `d == 0` as the guard: the precision loss starts long before that. */
    void Init(float eps = 1.0e-3f)
    {
        eps_ = eps;
        Reset();
    }

    /** Clears state. Assumes a resting input of 0.

        The first sample after a reset is the segment average from 0 to x[0]
        rather than W(x[0]) — a one-sample startup transient, inherent to the
        method and not worth special-casing. */
    void Reset()
    {
        x1_ = 0.0f;
    }

    template <class Nonlin>
    inline float Process(float x, const Nonlin& nl)
    {
        const float d = x - x1_;

        // Both ends come from *this* sample's curve. Caching F0(x1) from the
        // previous call would halve the work, but whenever the curve has moved
        // in between (warp or morph being modulated, a new table) the
        // numerator picks up the difference between two curves, and dividing
        // that by a small d gives spikes thousands of times full scale.
        //
        // The fallback converges to the quotient as d -> 0, with O(d^2) error.
        const float y = (std::fabs(d) < eps_) ? nl.W(0.5f * (x + x1_))
                                              : (nl.F0(x) - nl.F0(x1_)) / d;

        x1_ = x;
        return y;
    }

  private:
    float eps_;
    float x1_; /**< previous input */
};

/** Reference nonlinearity: a unit hard clipper.

    Not used by the 259 folder — this exists so the ADAA machinery can be
    tested against a case with a known closed form and a notoriously bad
    aliasing signature.
*/
struct HardClip
{
    inline float W(float x) const
    {
        if(x > 1.0f)
            return 1.0f;
        if(x < -1.0f)
            return -1.0f;
        return x;
    }

    inline float F0(float x) const
    {
        const float a = std::fabs(x);
        return a > 1.0f ? a - 0.5f : 0.5f * x * x;
    }
};

} // namespace bdsp

#endif

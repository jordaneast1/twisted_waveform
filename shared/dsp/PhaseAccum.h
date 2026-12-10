/*
Portable DSP for the Buchla 259e replica. No rack.hpp here — see HalfBand.h.
*/
#pragma once
#ifndef BDSP_PHASEACCUM_H
#define BDSP_PHASEACCUM_H

#include <cmath>

namespace bdsp
{
/** Phase accumulator that survives through-zero and audio-rate FM.

    DaisySP's Oscillator wraps with a single `if(phase > 1) phase -= 1`, which
    is correct only while the phase increment stays in [0, 1). Linear FM drives
    the increment negative and, at high index, past 1.0 — both cases leave that
    wrap behind and the oscillator falls apart. This wraps with floor() instead,
    so any increment is safe.
*/
class PhaseAccum
{
  public:
    PhaseAccum() {}
    ~PhaseAccum() {}

    void Init(float sample_rate)
    {
        sr_recip_ = 1.0f / sample_rate;
        phase_    = 0.0f;
        inc_      = 0.0f;
    }

    /** Sets the running frequency. Negative values run the phase backwards,
        which is what makes through-zero FM behave. */
    inline void SetFreq(float hz) { inc_ = hz * sr_recip_; }

    /** Phase increment per sample, signed. Bandlimiting needs this. */
    inline float inc() const { return inc_; }

    /** Current phase, in [0, 1). */
    inline float phase() const { return phase_; }

    inline void Reset(float phase = 0.0f) { phase_ = Wrap(phase); }

    /** Advances one sample and returns the phase *before* advancing. */
    inline float Process()
    {
        const float p = phase_;
        phase_        = Wrap(phase_ + inc_);
        return p;
    }

    /** Wraps into [0, 1) for any finite input, positive or negative. */
    static inline float Wrap(float x) { return x - std::floor(x); }

  private:
    float sr_recip_;
    float phase_;
    float inc_;
};

/** Sine core for the principal oscillator.

    The 259's principal oscillator feeds a sine into the folder, so no
    bandlimiting is needed here — a sine has no discontinuities to alias. All
    the aliasing risk in this module lives downstream, in the folder.
*/
class SineOsc
{
  public:
    void Init(float sample_rate) { phase_.Init(sample_rate); }

    inline void SetFreq(float hz) { phase_.SetFreq(hz); }
    inline void Reset(float phase = 0.0f) { phase_.Reset(phase); }
    inline float inc() const { return phase_.inc(); }

    /** \param pm phase modulation in cycles, added without disturbing the
                  accumulator, so FM index changes cannot make the pitch drift. */
    inline float Process(float pm = 0.0f)
    {
        const float p = phase_.Process() + pm;
        lastPhase_    = PhaseAccum::Wrap(p);
        return std::sin(6.28318530717958647692f * p);
    }

    /** Phase of the most recent Process(), wrapped to [0, 1).

        The memory banks are read by phase rather than by the sine's value, so
        they need this alongside the sample itself. */
    inline float lastPhase() const { return lastPhase_; }

  private:
    PhaseAccum phase_;
    float      lastPhase_ = 0.0f;
};

} // namespace bdsp

#endif

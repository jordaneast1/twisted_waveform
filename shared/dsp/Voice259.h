/*
Portable DSP for the 259e-style waveform generator.

Depends only on DaisySP and the C++ standard library — no rack.hpp — so this
whole file compiles unchanged on Daisy hardware. The VCV module is a thin
wrapper that reads knobs and CV, resolves them to the values below, and calls
Process().
*/
#pragma once
#ifndef BDSP_VOICE259_H
#define BDSP_VOICE259_H

#include <cmath>

#include "Synthesis/oscillator.h"
#include "Utility/dcblock.h"

#include "ADAA.h"
#include "HalfBand.h"
#include "PhaseAccum.h"
#include "Shaper.h"

namespace bdsp
{
/** A 259e-style dual oscillator: a wavetable-shaped principal oscillator, a
    modulation oscillator, and the internal routing between them.

    Signal flow of the principal oscillator, following the hardware:

        sine ──► WARP (drive amplitude) ──┬──► green shaper ──┐
                                          └──► red   shaper ──┴──► MORPH ──► out

    Two things worth knowing about this architecture:

    - The shaper is a *transfer function*, not a phase-indexed wavetable. WARP
      sets the amplitude of the sine driving it, so more warp reaches further
      along the curve and produces more harmonics. Timbre 1 is a straight line,
      so there warp only changes the level.
    - WARP is shared between the two tables and MORPH crossfades their outputs,
      so the shaping happens *before* the crossfade. The tables cannot be
      warped independently.

    The real 259e is a digital instrument whose aliasing is part of its
    character — the manual advertises "gorgeous aliasing in the upper regions".
    So AA_OFF is the default and the authentic setting. The anti-aliased modes
    exist for when you want the same architecture to behave itself.
*/
class Voice259
{
  public:
    /** Anti-aliasing for the principal oscillator's shaping stage. */
    enum AaMode
    {
        AA_OFF,      /**< point-sampled: authentic, gritty, aliases freely */
        AA_ADAA,     /**< antiderivative anti-aliasing at the base rate */
        AA_ADAA_OS4, /**< ADAA at 4x, decimated: cleanest, ~4x the cost */
    };

    enum ModShape
    {
        SHAPE_SAW,
        SHAPE_RECT,
        SHAPE_TRI,
    };

    void Init(float sample_rate)
    {
        baseSr_ = sample_rate;

        modOsc_.Init(sample_rate);
        modOsc_.SetAmp(1.0f);
        SetModShape(SHAPE_TRI);

        dcPrincipal_.Init(sample_rate);
        dcModAudio_.Init(sample_rate);

        adaa_.Init(kAdaaEps);
        decim_.Init();

        for(int i = 0; i < kNumTables; ++i)
        {
            MakeTable(i, false, greenTables_[i]);
            MakeTable(i, true, redTables_[i]);
        }
        SetTables(0, 1);

        SetAaMode(AA_OFF);

        prinFreq_  = 261.6256f;
        modFreq_   = 2.0f;
        warp_      = 0.0f;
        morph_     = 0.0f;
        modIndex_  = 0.0f;
        toMorph_ = toWarp_ = toPitch_ = false;
    }

    /** Changing this re-rates the principal oscillator, so call it on mode
        changes only, not per sample. */
    void SetAaMode(AaMode m)
    {
        aa_        = m;
        osFactor_  = (m == AA_ADAA_OS4) ? 4 : 1;
        prinOsc_.Init(baseSr_ * (float)osFactor_);
        adaa_.Reset();
        decim_.Reset();
    }

    inline void SetPrincipalFreq(float hz) { prinFreq_ = hz; }
    inline void SetModFreq(float hz) { modFreq_ = hz; }

    /** \param w01 drive into the shapers, 0 to 1, CV already summed in. */
    inline void SetWarp(float w01) { warp_ = Clamp01(w01); }

    /** \param m01 0 = all green, 1 = all red, CV already summed in. */
    inline void SetMorph(float m01) { morph_ = Clamp01(m01); }

    inline void SetModIndex(float i01) { modIndex_ = Clamp01(i01); }

    inline void SetModRouting(bool morph, bool warp, bool pitch)
    {
        toMorph_ = morph;
        toWarp_  = warp;
        toPitch_ = pitch;
    }

    /** Only an index change, as everything is set up in Init(). That matters
        because buttons are handled in the audio callback. */
    void SetTables(int green, int red)
    {
        greenIdx_ = Wrap8(green);
        redIdx_   = Wrap8(red);
    }

    /** Mem-skew offsets, which the hardware cross-wires: the *modulation*
        oscillator's FM knob and jack scan the principal's GREEN table, and the
        principal's own FM controls scan the RED one. Both tables belong to the
        principal oscillator; only the controls are split across the panel.

        While a bank is in memory mode its side's FM controls are commandeered,
        so external FM of that oscillator is unavailable — a real and
        documented side effect, not an oversight. */
    inline void SetMemOffsets(float green01, float red01)
    {
        if(green().isMemory())
            green().SetMemOffset(green01);
        if(red().isMemory())
            red().SetMemOffset(red01);
    }

    inline bool greenIsMemory() const { return green().isMemory(); }
    inline bool redIsMemory() const { return red().isMemory(); }

    void SetModShape(int shape)
    {
        modShape_ = shape;
        switch(shape)
        {
            case SHAPE_SAW:
                modOsc_.SetWaveform(daisysp::Oscillator::WAVE_POLYBLEP_SAW);
                modGain_ = 1.0f;
                break;
            case SHAPE_RECT:
                modOsc_.SetWaveform(daisysp::Oscillator::WAVE_POLYBLEP_SQUARE);
                // DaisySP scales its polyBLEP square by 0.707 (with a "// ?"
                // beside it in the source). Left alone, the rect shape would
                // modulate 3 dB shallower than saw and triangle and its CV
                // output would only reach 0.15..0.85.
                modGain_ = 1.0f / 0.707f;
                break;
            case SHAPE_TRI:
            default:
                // Deliberately the naive triangle, not WAVE_POLYBLEP_TRI.
                // DaisySP builds its bandlimited triangle by leaky-integrating
                // a square, and the leak is proportional to the phase
                // increment — so at LFO rates the integrator barely holds and
                // the shape degrades badly. Measured at 0.5 Hz it ranges
                // [-0.84, +1.57] instead of [-1, +1]: asymmetric, DC-offset,
                // and 57% over level. This oscillator's low range starts at
                // 0.25 Hz, so that is squarely where it would be used.
                //
                // The naive triangle is exact and symmetric at every
                // frequency. It costs some aliasing at the top of the audio
                // range, but a triangle's harmonics fall off as 1/n^2, so
                // there is little up there to alias.
                modOsc_.SetWaveform(daisysp::Oscillator::WAVE_TRI);
                modGain_ = 1.0f;
                break;
        }
    }

    /** The green and red LEDs under the morph knob show the resulting balance,
        including modulation, so the panel needs the post-modulation value. */
    inline float morphResolved() const { return morphNow_; }
    inline float warpResolved() const { return warpNow_; }
    inline float modSignal() const { return modNow_; }

    /** \param principal principal oscillator audio, about +/-1
        \param modAudio  modulation oscillator as audio, about +/-1
        \param modCv     modulation oscillator as a unipolar CV, 0 to 1 */
    void Process(float& principal, float& modAudio, float& modCv)
    {
        // DaisySP's oscillator wraps its phase by at most one cycle per sample,
        // so at or above the sample rate the phase runs away. That soon reaches
        // the pitch modulation as a NaN, which then lodges in the DC blockers
        // for good. Pitch tracking plus a few volts of CV is enough to get there.
        modOsc_.SetFreq(std::fmin(modFreq_, 0.99f * baseSr_));
        const float mod = modOsc_.Process() * modGain_;
        modNow_         = mod;

        const float depth = mod * modIndex_;

        // One shared index feeds every enabled destination — the hardware has
        // no per-destination depth control. Warp moves twice as far as morph
        // does, and on past the top of its knob.
        const float warpNow  = Clamp(warp_ + (toWarp_ ? 2.0f * depth : 0.0f), 2.0f);
        const float morphNow = Clamp01(morph_ + (toMorph_ ? depth : 0.0f));
        warpNow_             = warpNow;
        morphNow_            = morphNow;

        float freq = prinFreq_;
        if(toPitch_)
            freq *= std::exp2(depth * kPitchModOctaves);

        prinOsc_.SetFreq(freq);

        // Each shaper owns how warp maps into its own domain. For a memory
        // bank that means the scope of swept memory, which is why the two
        // banks share one warp knob but keep independent offsets.
        green().SetWarp(warpNow);
        red().SetWarp(warpNow);

        FoldPair mix = {&green(), &red(), morphNow, 0.0f};

        float out;
        if(osFactor_ == 1)
        {
            out = ShapeOne(mix);
        }
        else
        {
            float q[4];
            for(int k = 0; k < 4; ++k)
                q[k] = ShapeOne(mix);
            out = decim_.Process(q);
        }

        // Table b has even harmonics and any asymmetric curve offsets the
        // signal, so the AC-coupled outputs of the hardware are load-bearing.
        principal = dcPrincipal_.Process(out);
        modAudio  = dcModAudio_.Process(mod);
        // The hardware's CV output is unipolar; polyBLEP overshoot would
        // otherwise push it slightly outside its stated range.
        modCv = Clamp01(0.5f * (mod + 1.0f));
    }

  private:
    inline Shaper&       green() { return greenTables_[greenIdx_]; }
    inline Shaper&       red() { return redTables_[redIdx_]; }
    inline const Shaper& green() const { return greenTables_[greenIdx_]; }
    inline const Shaper& red() const { return redTables_[redIdx_]; }

    /** Two shapers crossfaded, presented as one nonlinearity.

        ADAA1's numerator is linear in F0 and its fallback is linear in W, so
        blending the curves before the ADAA step gives the same answer as
        blending two ADAA outputs, for one divide instead of two. */
    struct FoldPair
    {
        const Shaper* green;
        const Shaper* red;
        float         m;
        float         phase; /**< memory banks read by phase, not by x */

        inline float W(float x) const
        {
            const float g = green->W(x, phase);
            return g + m * (red->W(x, phase) - g);
        }
        inline float F0(float x) const
        {
            const float g = green->F0(x);
            return g + m * (red->F0(x) - g);
        }
    };

    inline float ShapeOne(FoldPair& mix)
    {
        const float s = prinOsc_.Process();
        mix.phase     = prinOsc_.lastPhase();

        // A memory bank is a function of phase, not of the sine, so it has no
        // antiderivative in x and ADAA does not apply. Point sampling is the
        // authentic behaviour for those tables regardless.
        const bool memory = green().isMemory() || red().isMemory();

        return (aa_ == AA_OFF || memory) ? mix.W(s) : adaa_.Process(s, mix);
    }

    static inline float Clamp(float x, float hi)
    {
        return x < 0.0f ? 0.0f : (x > hi ? hi : x);
    }

    static inline float Clamp01(float x)
    {
        return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
    }

    static inline int Wrap8(int i)
    {
        i %= 8;
        return i < 0 ? i + 8 : i;
    }

    /** Depth of the internal pitch modulation at full index, as measured from
        Softube's 259e. */
    static constexpr float kPitchModOctaves = 0.5f;

    /** The shapers work on a normalised +/-1, so the ADAA guard scales down
        from the 1e-3 that suits a +/-10 V curve. */
    static constexpr float kAdaaEps = 1.0e-4f;

    float baseSr_;
    int   osFactor_;
    AaMode aa_;

    SineOsc             prinOsc_;
    daisysp::Oscillator modOsc_;
    int                 modShape_;
    float               modGain_ = 1.0f;

    static constexpr int kNumTables = 8;
    Shaper greenTables_[kNumTables], redTables_[kNumTables];
    int    greenIdx_ = 0, redIdx_ = 1;

    ADAA1          adaa_;
    Decimator4x<8> decim_;

    daisysp::DcBlock dcPrincipal_, dcModAudio_;

    float prinFreq_, modFreq_;
    float warp_, morph_, modIndex_;
    bool  toMorph_, toWarp_, toPitch_;

    float warpNow_ = 0.0f, morphNow_ = 0.0f, modNow_ = 0.0f;
};

} // namespace bdsp

#endif

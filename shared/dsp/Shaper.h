/*
Portable DSP for the 259e-style waveform generator. No rack.hpp here.
*/
#pragma once
#ifndef BDSP_SHAPER_H
#define BDSP_SHAPER_H

#include <cmath>
#include "MemoryBank.h"
#include "Timbres.h"

namespace bdsp
{
/** One waveshape table.

    The principal oscillator's sine is fed through two of these and MORPH
    crossfades their outputs. W() takes the raw sine on [-1, 1].

    WARP sets how loud the sine is when it reaches the table, and that is all it
    does. The knob takes it from 20% to 60% of the table. Modulation can push on
    to the whole of it. On the shaped timbres a louder sine reaches
    further into the table and picks up more harmonics. Timbre 1 has no table,
    so there warp is only a level control: a sine stays a sine.

    F0() is W()'s first antiderivative with F0(0) = 0, for the optional ADAA
    anti-aliasing.
*/
class Shaper
{
  public:
    enum Type
    {
        SINE,   /**< the sine, at whatever level warp sets */
        TABLE,  /**< one of the shaping tables in Timbres.h */
        MEMORY, /**< raw program bytes played back as a waveform */
    };

    Shaper() { InitSine(); }

    void InitSine()
    {
        type_ = SINE;
        SetWarp(0.0f);
    }

    void InitTable(const Timbres::Table* table)
    {
        type_  = TABLE;
        table_ = table;
        SetWarp(0.0f);
    }

    /** One of the a/b/c memory banks: raw program bytes read out as a
        waveform, 8-bit and deliberately not band-limited.

        \param bank 0, 1 or 2 for a, b and c, which start in different regions
                    of the blob so they sound distinct at the same offset. */
    void InitMemory(int bank)
    {
        type_      = MEMORY;
        memBase_   = (float)(bank % 3) / 3.0f;
        memOffset_ = 0.0f;

        // Centre on the blob's mean rather than the midpoint of its extremes,
        // and scale by whichever side reaches furthest. That keeps the output
        // inside [-1, 1] with no DC for the blocker to chase, so these banks
        // sit at the same level as every other table instead of jumping ~3 dB.
        memMid_ = kMemBlobMean;
        const float up = (float)kMemBlobHi - kMemBlobMean;
        const float dn = kMemBlobMean - (float)kMemBlobLo;
        memScale_ = 1.0f / (up > dn ? up : dn);

        SetWarp(0.0f);
    }

    inline bool isMemory() const { return type_ == MEMORY; }

    /** Where in memory the read window sits — the FM knob, cross-wired from
        the other oscillator's section. \param o01 0 to 1, wrapped. */
    inline void SetMemOffset(float o01)
    {
        memOffset_ = o01;
        UpdateWindow();
    }

    /** \param w warp. 0 to 1 is the knob, and modulation reaches 2. Cheap
                 enough to call per sample. */
    inline void SetWarp(float w)
    {
        warp_ = w < 0.0f ? 0.0f : (w > 2.0f ? 2.0f : w);

        drive_ = 0.2f + 0.4f * warp_;

        if(type_ == MEMORY)
            UpdateWindow();
    }

    /** \param x     the driving sine, on [-1, 1]
        \param phase the oscillator's phase, on [0, 1)

        Most tables shape the sine and ignore the phase. The memory banks do
        the opposite: they are played back *by phase*, so the sine's value is
        irrelevant to them. */
    inline float W(float x, float phase) const
    {
        switch(type_)
        {
            case TABLE: return Timbres::W(*table_, drive_ * x);
            case MEMORY: return MemRead(phase);
            case SINE:
            default: return kSineLevel * drive_ * x;
        }
    }

    /** Only meaningful for the tables that are functions of the sine.

        A memory bank is a function of phase, not of x, so it has no
        antiderivative in x and ADAA cannot be applied to it. Voice259 detects
        that and falls back to point sampling, which is the authentic
        behaviour anyway — the manual sells the aliasing as the feature. */
    inline float F0(float x) const
    {
        switch(type_)
        {
            // For W(x) = T(s*x) the antiderivative is F0_T(s*x) / s.
            case TABLE: return Timbres::F0(*table_, drive_ * x) / drive_;
            case MEMORY:
            case SINE:
            default: return 0.5f * kSineLevel * drive_ * x * x;
        }
    }

  private:
    /** Reads one byte of program memory, scaled to [-1, 1].

        No interpolation and no band-limiting: the bytes are stepped through
        exactly as stored. That is the point of the mode. */
    inline float MemRead(float phase) const
    {
        const float u = memStart_ + memSpan_ * phase;

        int i = (int)u;
        if(i < 0)
            i = 0;
        else if(i >= kMemBlobSize)
            i = kMemBlobSize - 1;

        return ((float)kMemBlob[i] - memMid_) * memScale_;
    }

    void UpdateWindow()
    {
        // Bytes consumed per oscillator cycle. Warp is the "scope of swept
        // memory": a handful of bytes gives a coarse stepped waveform, a few
        // thousand undersamples the code into broadband noise. Warp beyond the
        // knob's range adds nothing here.
        memSpan_ = 4.0f * std::exp2((warp_ > 1.0f ? 1.0f : warp_) * 11.0f);

        float frac = memBase_ + memOffset_;
        frac -= std::floor(frac);

        // Keep the window inside the blob rather than wrapping it, so a sweep
        // never tears across the end of memory.
        const float maxStart = (float)kMemBlobSize - memSpan_;
        memStart_            = frac * (maxStart > 0.0f ? maxStart : 0.0f);
    }

    /** Puts timbre 1 at a quarter of full scale when the warp knob is at its
        top (drive 0.6), which is its measured level next to the tables. */
    static constexpr float kSineLevel = 0.25f / 0.6f;

    Type                  type_;
    const Timbres::Table* table_ = nullptr;
    float                 warp_  = 0.0f;
    float                 drive_ = 1.0f;

    float memBase_ = 0.0f;   /**< where bank a, b or c starts */
    float memOffset_ = 0.0f; /**< the FM knob, 0 to 1 */
    float memStart_ = 0.0f;  /**< first byte of the read window */
    float memSpan_ = 4.0f;   /**< bytes consumed per oscillator cycle */
    float memMid_ = 128.0f, memScale_ = 1.0f / 128.0f;
};

/** The eight timbres, in panel order: 1 2 3 4 5 a b c.

    Green and red are the same for 1, a, b and c. For 2 to 5 they are different
    tables altogether.

    \param index 0-7
    \param red   selects the red bank
*/
inline void MakeTable(int index, bool red, Shaper& out)
{
    if(index == 0)
        out.InitSine();
    else if(index <= kShapedTimbres)
        out.InitTable(Timbres::Get(index - 1, red));
    else
        // a, b, c: portions of the module's own program read back as a
        // waveform, each starting in a different region of the blob.
        out.InitMemory(index - 1 - kShapedTimbres);
}

} // namespace bdsp

#endif

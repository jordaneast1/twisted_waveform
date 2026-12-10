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
        MEMORY, /**< one of the memory banks in MemoryBank.h */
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

    /** One of the a/b/c memory banks, which are shaping tables too, only much
        longer. The sine sweeps the stretch either side of the mem skew
        position. \param bank 0, 1 or 2 for a, b and c. */
    void InitMemory(int bank)
    {
        type_ = MEMORY;
        mem_  = MemoryBank::Get(bank);
        SetMemOffset(0.0f);
        SetWarp(0.0f);
    }

    inline bool isMemory() const { return type_ == MEMORY; }

    /** Mem skew: where in memory the sine is centred. That's the FM knob,
        cross-wired from the other oscillator's section, and it moves in 4096
        steps. \param o01 0 to 1 */
    inline void SetMemOffset(float o01)
    {
        o01        = o01 < 0.0f ? 0.0f : (o01 > 1.0f ? 1.0f : o01);
        memCentre_ = 8.0f * (float)(int)(o01 * 4096.0f + 0.5f) + kMemFirstCentre;
    }

    /** \param w warp. 0 to 1 is the knob, and modulation reaches 2. Cheap
                 enough to call per sample. */
    inline void SetWarp(float w)
    {
        warp_ = w < 0.0f ? 0.0f : (w > 2.0f ? 2.0f : w);

        drive_ = 0.2f + 0.4f * warp_;
    }

    /** \param x the driving sine, on [-1, 1] */
    inline float W(float x) const
    {
        switch(type_)
        {
            case TABLE: return Timbres::W(*table_, drive_ * x);
            case MEMORY: return MemRead(x);
            case SINE:
            default: return kSineLevel * drive_ * x;
        }
    }

    /** Not for the memory banks.

        The memory banks have no antiderivative worth keeping, at 400 KB for the
        three, so Voice259 point samples them instead. That's authentic anyway,
        as the manual sells the aliasing as the feature. */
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
    /** No interpolation and no band-limiting: memory is stepped through one
        word at a time, as on the hardware. */
    inline float MemRead(float x) const
    {
        int i = (int)(memCentre_ + kMemReach * drive_ * x);
        i     = i < 0 ? 0 : (i > MemoryBank::kWords - 1 ? MemoryBank::kWords - 1 : i);
        return (float)mem_[i] * (1.0f / 32767.0f);
    }

    /** Words either side of the centre that a full-level sine sweeps. */
    static constexpr float kMemReach = 1022.9f;

    /** The centre when mem skew is at zero. */
    static constexpr float kMemFirstCentre = 204.92f;

    /** Puts timbre 1 at a quarter of full scale when the warp knob is at its
        top (drive 0.6), which is its measured level next to the tables. */
    static constexpr float kSineLevel = 0.25f / 0.6f;

    Type                  type_;
    const Timbres::Table* table_ = nullptr;
    float                 warp_  = 0.0f;
    float                 drive_ = 1.0f;

    const int16_t* mem_       = nullptr;
    float          memCentre_ = kMemFirstCentre;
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
        // Green and red read the same memory, each at its own position.
        out.InitMemory(index - 1 - kShapedTimbres);
}

} // namespace bdsp

#endif

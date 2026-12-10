/*
Portable DSP for the 259e-style waveform generator. No rack.hpp here.
*/
#pragma once
#ifndef BDSP_MEMORYBANK_H
#define BDSP_MEMORYBANK_H

#include <cstdint>

namespace bdsp
{
/** The a/b/c memory banks: three stretches of memory, 33184 words each.

    On the 259e these aren't designed waveforms. They are portions of the
    module's own program, read as if they were timbre tables. The contents here
    were measured from recordings of Softube's 259e, a licensed port, and not
    taken from its code. On the hardware they change with each power-up.

    Bank a is mostly program: noise, with long silences. Banks b and c include
    the red and the green timbre tables, seven curves of 2048 words one after
    another, three of which no panel timbre uses. Program follows in c.

    Stored packed in flash and expanded into RAM by the first call to Get().
*/
class MemoryBank
{
  public:
    static constexpr int kWords = 33184;

    /** \param bank 0, 1 or 2 for a, b and c.

        The first call is too slow for the audio thread. Voice259::Init() makes
        it. */
    static const int16_t* Get(int bank)
    {
        static const MemoryBank all;
        return all.words_[bank];
    }

  private:
    struct Segment
    {
        int16_t  bank;
        uint16_t first, words, data;
        int16_t  start;
        int16_t  step; /**< for ADPCM, or -1 for plain bytes */
    };

    static const Segment kSegments[];
    static const int     kNumSegments;
    static const int     kByteScale;
    static const int16_t kSteps[89];
    static const uint8_t kData[];

    MemoryBank()
    {
        int16_t* to    = words_[0];
        int16_t* end   = words_[0] + 3 * kWords;
        int      value = 0;

        for(int s = 0; s < kNumSegments; ++s)
        {
            const Segment& seg = kSegments[s];

            // Silence is whatever value memory was left at, so that there's no
            // edge to hear going into it.
            int16_t* first = words_[seg.bank] + seg.first;
            while(to < first)
                *to++ = (int16_t)value;

            const uint8_t* in = kData + seg.data;
            if(seg.step < 0)
            {
                for(int i = 0; i < seg.words; ++i)
                    *to++ = (int16_t)(value = (int8_t)in[i] * kByteScale);
                continue;
            }

            // IMA-style ADPCM, low nibble first.
            int index = seg.step;
            value     = seg.start;
            for(int i = 0; i < seg.words; ++i)
            {
                const int code = (i & 1) ? in[i / 2] >> 4 : in[i / 2] & 15;
                const int step = kSteps[index];

                int diff = step >> 3;
                if(code & 1)
                    diff += step >> 2;
                if(code & 2)
                    diff += step >> 1;
                if(code & 4)
                    diff += step;

                value += (code & 8) ? -diff : diff;
                value = value > 32767 ? 32767 : (value < -32768 ? -32768 : value);
                *to++ = (int16_t)value;

                index += (code & 4) ? 2 * (code & 3) + 2 : -1;
                index = index < 0 ? 0 : (index > 88 ? 88 : index);
            }
        }
        while(to < end)
            *to++ = (int16_t)value;
    }

    int16_t words_[3][kWords];
};

} // namespace bdsp

#endif

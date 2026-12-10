/*
Portable DSP for the 259e-style waveform generator. No rack.hpp here.
*/
#pragma once
#ifndef BDSP_MEMORYBANK_H
#define BDSP_MEMORYBANK_H

namespace bdsp
{
/** Twist's own source code, as bytes.

    The 259e's a/b/c timbre banks are not wavetables. The manual is blunt about
    it: "tables a, b and c are actually not tables in the classical sense — they
    are simply portions of the 259e operating program, full of unpredictable
    noise and frequent silences". The module points its table-reading pointer at
    its own firmware and plays the bytes back as audio.

    MemoryBank.cpp reproduces that literally, with this plugin's source standing
    in for the 259e's ROM. Sweeping the offset walks through the code, and at
    offset 0 what you hear is the shaper and voice — the code doing the reading.

    kMemBlobLo/Hi are the actual byte extremes of the blob. Source text lives in
    a narrow band (mostly 32..126), so mapping it as if it spanned 0..255 would
    produce a quiet, heavily DC-offset signal. Rescaling by the real extremes
    restores full contrast, and has a pleasant side effect: runs of indentation
    become sustained flat segments, which is where the "frequent silences"
    character comes from.

    kMemBlobMean is the read stage's zero point. Byte values are not centred
    between the extremes — text clusters around lowercase letters — so centring
    on (lo+hi)/2 would hand the output DC blocker a large offset to remove,
    which shifts the waveform's peak and makes these banks noticeably louder
    than the other tables. Centring on the mean avoids that.

    Regenerate with gen_membank.py.
*/
extern const unsigned char kMemBlob[];
extern const int           kMemBlobSize;
extern const unsigned char kMemBlobLo;
extern const unsigned char kMemBlobHi;
extern const float         kMemBlobMean;

} // namespace bdsp

#endif

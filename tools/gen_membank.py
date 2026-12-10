"""Packs the measured a/b/c memory banks into shared/dsp/MemoryBank.cpp.

    python gen_membank.py path/to/membanks.npz

The input holds three float arrays a, b and c, one value per word of memory,
at the level the module plays them. Each bank is mostly silence, so only the
busy stretches are stored: curves as 4-bit ADPCM, code noise as plain bytes.

Needs numpy. Run by hand; the output is checked in.
"""
import os
import sys

import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), os.pardir))
OUT = os.path.join(ROOT, "shared", "dsp", "MemoryBank.cpp")
WORDS = 33184
BYTE_SCALE = 260  # int16 units per step of an 8-bit word

STEPS = [7]
while len(STEPS) < 89:
    STEPS.append(min(32767, int(STEPS[-1] * 1.1) + (1 if len(STEPS) < 20 else 0)))
TURN = [-1, -1, -1, -1, 2, 4, 6, 8]

# (bank, first word, end, kind). Curves are split where they jump.
CURVES = [11468 + 2048 * i + 1 for i in range(8)]
NOISY = (15565, 17613, 19661)  # curves in bank b too busy for ADPCM
SEGMENTS = [
    (0, 0, 8, "byte"),
    (0, 3256, 5376, "byte"),
    (0, 5376, 7440, "adpcm"),
    (0, 7440, 13904, "byte"),
    (0, 27840, 27944, "byte"),
    (0, 29376, 29560, "byte"),
]
for bank in (1, 2):
    # A few words either side, to keep the edges between curves and silence.
    SEGMENTS += [(bank, 0, 8, "byte"), (bank, CURVES[0] - 8, CURVES[0], "byte")]
    SEGMENTS += [
        (bank, a, b, "byte" if bank == 1 and a in NOISY else "adpcm")
        for a, b in zip(CURVES, CURVES[1:])
    ]
    SEGMENTS += [(bank, CURVES[-1], CURVES[-1] + 8, "byte")]
SEGMENTS[-1:] = [SEGMENTS[-1], (2, 27840, 33184, "byte")]
k = SEGMENTS.index((2, 0, 8, "byte"))
SEGMENTS[k:k] = [(1, 27840, 27944, "byte"), (1, 29376, 29560, "byte")]


def clip16(v):
    return max(-32768, min(32767, v))


def step_decode(code, pred, index):
    step = STEPS[index]
    diff = step >> 3
    if code & 1:
        diff += step >> 2
    if code & 2:
        diff += step >> 1
    if code & 4:
        diff += step
    pred = clip16(pred - diff if code & 8 else pred + diff)
    return pred, max(0, min(88, index + TURN[code & 7]))


def adpcm(x, index):
    """Returns (start value, codes, decoded)."""
    start = pred = int(x[0])
    codes, out = [], []
    for i, want in enumerate(x):
        nxt = x[min(i + 1, len(x) - 1)]
        best = None
        for code in range(16):
            p, n = step_decode(code, pred, index)
            # One sample of lookahead, so a jump is seen coming.
            ahead = min(abs(step_decode(c, p, n)[0] - nxt) for c in (0, 3, 7, 8, 11, 15))
            cost = (p - want) ** 2 + 0.3 * ahead ** 2
            if best is None or cost < best[0]:
                best = (cost, code, p, n)
        _, code, pred, index = best
        codes.append(code)
        out.append(pred)
    return start, codes, np.array(out)


def main():
    banks = np.load(sys.argv[1])
    banks = [np.round(banks[k][:WORDS] * 32767).astype(int) for k in "abc"]
    data, rows = bytearray(), []
    for bank, a, b, kind in SEGMENTS:
        x = banks[bank][a:b]
        if kind == "byte":
            v = np.clip(np.round(x / BYTE_SCALE), -127, 127).astype(int)
            start, index, dec = 0, 0, v * BYTE_SCALE
            at = len(data)
            data += bytes((v & 255).tolist())
        else:
            tries = [(s,) + adpcm(x, s) for s in range(0, 72, 8)]
            index, start, codes, dec = min(tries, key=lambda t: ((t[3] - x) ** 2).sum())
            at = len(data)
            codes += [0] * (len(codes) % 2)
            data += bytes(lo | hi << 4 for lo, hi in zip(codes[::2], codes[1::2]))
        snr = 10 * np.log10(np.var(x) / max(np.mean((dec - x) ** 2), 1e-9))
        print("abc"[bank], a, b, kind, "SNR %.1f dB" % snr)
        rows.append((bank, a, b - a, at, start, index if kind == "adpcm" else -1))

    o = ["/*", " GENERATED FILE. Do not edit by hand. See tools/gen_membank.py.", "*/",
         '#include "MemoryBank.h"', "", "namespace bdsp", "{", "// clang-format off",
         "const MemoryBank::Segment MemoryBank::kSegments[] = {",
         "    // bank, first word, words, data offset, start value, start step (-1: bytes)"]
    o += ["    {%d, %d, %d, %d, %d, %d}," % r for r in rows]
    o += ["};", "const int MemoryBank::kNumSegments = %d;" % len(rows),
          "const int MemoryBank::kByteScale = %d;" % BYTE_SCALE, "",
          "const int16_t MemoryBank::kSteps[89] = {"]
    o += ["    " + ",".join(map(str, STEPS[i:i + 15])) + "," for i in range(0, 89, 15)]
    o += ["};", "", "const uint8_t MemoryBank::kData[] = {"]
    o += ["    " + ",".join(map(str, data[i:i + 24])) + "," for i in range(0, len(data), 24)]
    o += ["};", "// clang-format on", "", "} // namespace bdsp", ""]
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(o))
    print(len(data), "bytes")


if __name__ == "__main__":
    main()

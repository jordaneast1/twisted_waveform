"""Bakes Twist's own source code into shared/dsp/MemoryBank.cpp.

The 259e's a/b/c timbre banks are not wavetables — they are portions of the
module's own firmware played back as audio. This reproduces that literally:
the plugin's source is embedded as a byte blob and read out as a waveform.

Run this by hand when you want to refresh the snapshot. It is deliberately NOT
wired into the Makefile: every build would otherwise change the blob, which
would change the source, which would change the blob.

    python gen_membank.py
"""
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), os.pardir))
OUT = os.path.join(ROOT, "shared", "dsp", "MemoryBank.cpp")

# Order matters — it is the order you hear when sweeping the offset. The
# shaper and voice come first so the code doing the reading is what you hear
# at offset 0.
FILES = [
    "shared/dsp/Shaper.h",
    "shared/dsp/Voice259.h",
    "shared/dsp/Timbres.h",
    "shared/dsp/HalfBand.h",
    "shared/dsp/ADAA.h",
    "shared/dsp/PhaseAccum.h",
    "vcv/src/Twist.cpp",
]

SIZE = 32768


def main():
    blob = bytearray()
    manifest = []
    for rel in FILES:
        p = os.path.join(ROOT, rel.replace("/", os.sep))
        with open(p, "rb") as f:
            data = f.read()
        manifest.append((rel, len(blob), len(data)))
        blob += data
        if len(blob) >= SIZE:
            break

    original = len(blob)
    # Loop the source rather than zero-padding: silence would be a dead spot
    # in the sweep, and there is no reason to have one.
    while len(blob) < SIZE:
        blob += blob[: SIZE - len(blob)]
    blob = bytes(blob[:SIZE])

    lo, hi = min(blob), max(blob)
    mean = sum(blob) / float(len(blob))

    lines = []
    lines.append("/*")
    lines.append(" GENERATED FILE — do not edit by hand.")
    lines.append(" Regenerate with gen_membank.py (in tools/; it is run")
    lines.append(" manually, not from the Makefile, so that building does not keep")
    lines.append(" invalidating its own input).")
    lines.append("")
    lines.append(" This is Twist's own source code, verbatim, as bytes. The 259e's a/b/c")
    lines.append(" timbre banks play back portions of the module's own program memory as")
    lines.append(" audio; this is the same trick, and the code you hear at offset 0 is the")
    lines.append(" code that reads it.")
    lines.append("")
    lines.append(" Contents, in sweep order:")
    for rel, off, ln in manifest:
        lines.append("   %-24s offset %6d  length %6d" % (rel, off, ln))
    if original < SIZE:
        lines.append("   (source is %d bytes; looped to fill %d)" % (original, SIZE))
    lines.append("*/")
    lines.append('#include "MemoryBank.h"')
    lines.append("")
    lines.append("namespace bdsp")
    lines.append("{")
    lines.append("const int kMemBlobSize = %d;" % SIZE)
    lines.append("")
    lines.append("// Source text occupies a narrow slice of the byte range, so the read")
    lines.append("// stage rescales by these rather than assuming 0..255 — otherwise every")
    lines.append("// sample would land in a compressed band well below zero.")
    lines.append("//")
    lines.append("// The mean matters as much as the extremes: byte values are not centred")
    lines.append("// between them (text clusters around lowercase letters), so centring on")
    lines.append("// (lo+hi)/2 leaves a large DC offset for the output blocker to remove,")
    lines.append("// which shifts the peak and makes these banks louder than every other")
    lines.append("// table. Centring on the mean keeps them level-matched.")
    lines.append("const unsigned char kMemBlobLo = %d;" % lo)
    lines.append("const unsigned char kMemBlobHi = %d;" % hi)
    lines.append("const float kMemBlobMean = %.4ff;" % mean)
    lines.append("")
    lines.append("const unsigned char kMemBlob[%d] = {" % SIZE)
    for i in range(0, SIZE, 20):
        chunk = blob[i:i + 20]
        lines.append("    " + "".join("%d," % b for b in chunk))
    lines.append("};")
    lines.append("")
    lines.append("} // namespace bdsp")

    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")

    print("wrote %s" % OUT)
    print("blob %d bytes, byte range %d..%d, mean %.1f" % (SIZE, lo, hi, mean))
    for rel, off, ln in manifest:
        print("   %-24s offset %6d  length %6d" % (rel, off, ln))

    # A quick look at the character of the data, since that is what you hear.
    runs = 0
    longest = 0
    cur = 1
    for i in range(1, SIZE):
        if blob[i] == blob[i - 1]:
            cur += 1
        else:
            if cur >= 4:
                runs += 1
            longest = max(longest, cur)
            cur = 1
    print("runs of >=4 identical bytes: %d   longest run: %d" % (runs, longest))
    print("(runs read as flat segments - the 'frequent silences' character)")


if __name__ == "__main__":
    main()

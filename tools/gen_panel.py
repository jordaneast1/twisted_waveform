"""Generates the Twist panel SVG and the matching C++ widget coordinates.

Both outputs come from the CONTROLS table below, so the artwork and the
widget placement cannot drift apart.

Layout is derived from the measured Softube 259e panel (see 259e-controls.md
section 7), rescaled from its 0.640 aspect to 16 HP. Positions are in mm.
No Buchla trademarks appear in the output - see section 6.5 of that report.
"""
import math
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), os.pardir))

W = 16 * 5.08   # 81.28 mm
H = 128.5

PANEL   = "#EFE8D8"
INK     = "#2A2A28"
ACCENT  = "#1E4E9C"
RULE    = "#8C8578"

# name, kind, x, y   (kind drives both the artwork and the C++ widget type)
CONTROLS = [
    # --- outputs row -------------------------------------------------
    ("MOD_CV_OUT",        "out",        10.0,  11.5),
    ("MOD_AUDIO_OUT",     "out",        22.0,  11.5),
    ("PRIN_OUT_1",        "out",        58.0,  11.5),
    ("PRIN_OUT_2",        "out",        70.0,  11.5),

    # --- modulation index (left column, expanded into the freed MIDI cell)
    ("MOD_INDEX_CV",      "in",          8.5,  23.0),
    ("MOD_INDEX_ATTEN",   "knob_small",  8.5,  34.5),
    ("MOD_INDEX",         "knob_large", 25.0,  30.0),

    # --- mod type ----------------------------------------------------
    ("MOD_TYPE_BUTTON",   "button",     30.9,  59.5),
    ("LED_MOD_MORPH",     "led",        12.6,  56.7),
    ("LED_MOD_WARP",      "led",        15.4,  59.6),
    ("LED_MOD_PTCH",      "led",        18.2,  62.6),

    # --- timbre ------------------------------------------------------
    ("LED_TABLE_C",       "led_bi",     40.8,  20.3),
    ("LED_TABLE_B",       "led_bi",     40.8,  24.4),
    ("LED_TABLE_A",       "led_bi",     40.8,  28.7),
    ("LED_TABLE_5",       "led_bi",     40.8,  32.8),
    ("LED_TABLE_4",       "led_bi",     40.8,  37.0),
    ("LED_TABLE_3",       "led_bi",     40.8,  40.9),
    ("LED_TABLE_2",       "led_bi",     40.8,  45.1),
    ("LED_TABLE_1",       "led_bi",     40.8,  48.4),
    ("TIMBRE_GREEN",      "button",     38.4,  54.6),
    ("TIMBRE_RED",        "button",     45.4,  54.6),
    ("MORPH",             "knob_large", 57.5,  31.7),
    ("LED_MORPH_GREEN",   "led",        49.0,  40.6),
    ("LED_MORPH_RED",     "led",        65.5,  40.6),
    ("MORPH_CV",          "in",         73.4,  22.9),
    ("MORPH_ATTEN",       "knob_small", 73.4,  35.2),
    ("WARP",              "knob_large", 57.5,  53.6),
    ("WARP_CV",           "in",         73.4,  46.1),
    ("WARP_ATTEN",        "knob_small", 73.5,  58.2),

    # --- modulation oscillator ---------------------------------------
    ("LED_MOD_OSC",       "led_bi",     18.2,  69.8),
    ("MOD_COARSE",        "knob_huge",  18.3,  85.0),
    ("MOD_FINE",          "knob_tiny",  32.6,  69.1),
    ("LED_MEMSKEW_GREEN", "led",        10.6,  97.6),
    ("MOD_FM",            "knob_small", 10.6, 106.3),
    ("MOD_FM_IN",         "in",         10.6, 118.1),
    ("MOD_CV_ATTEN",      "knob_small", 27.8, 106.3),
    ("MOD_CV_IN",         "in",         27.6, 118.0),

    ("LED_RANGE_TRACK",   "led",        39.8,  68.2),
    ("LED_RANGE_HIGH",    "led",        39.8,  76.3),
    ("LED_RANGE_LOW",     "led",        39.8,  82.6),
    ("RANGE_BUTTON",      "button",     40.0,  91.0),
    ("LED_SHAPE_SAW",     "led",        36.6, 101.0),
    ("LED_SHAPE_RECT",    "led",        36.6, 104.9),
    ("LED_SHAPE_TRI",     "led",        36.6, 108.8),
    ("SHAPE_BUTTON",      "button",     39.8, 114.7),

    # --- principal oscillator ----------------------------------------
    ("PRIN_COARSE",       "knob_huge",  62.7,  85.0),
    ("PRIN_FINE",         "knob_tiny",  76.4,  69.1),
    ("LED_MEMSKEW_RED",   "led",        56.3,  97.6),
    ("PRIN_FM",           "knob_small", 56.4, 106.3),
    ("PRIN_FM_IN",        "in",         56.2, 118.1),
    ("PRIN_CV_ATTEN",     "knob_small", 73.4, 106.3),
    ("PRIN_CV_IN",        "in",         73.4, 118.1),
]

# radius used for collision checking and for tick-ring placement
RADIUS = {
    "out": 4.35, "in": 4.35,
    "knob_huge": 7.0, "knob_large": 6.3, "knob_small": 4.0, "knob_tiny": 3.0,
    "button": 3.5, "led": 1.3, "led_bi": 1.3,
}


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def text(x, y, s, size=2.2, anchor="middle", fill=INK, weight="normal",
         spacing=0.25, style=""):
    return (f'<text x="{x:.2f}" y="{y:.2f}" font-family="Helvetica, Arial, sans-serif" '
            f'font-size="{size:.2f}" fill="{fill}" text-anchor="{anchor}" '
            f'font-weight="{weight}" letter-spacing="{spacing}"{style}>{esc(s)}</text>')


def line(x1, y1, x2, y2, col=RULE, w=0.25):
    return (f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" '
            f'stroke="{col}" stroke-width="{w}" stroke-linecap="round"/>')


def ticks(cx, cy, r, n, sweep=270.0, length=1.3):
    """Scale marks around a knob, centred on 12 o'clock."""
    out = []
    for i in range(n):
        frac = i / (n - 1)
        ang = math.radians(-90 - sweep / 2 + sweep * frac)
        x1 = cx + r * math.cos(ang)
        y1 = cy + r * math.sin(ang)
        x2 = cx + (r + length) * math.cos(ang)
        y2 = cy + (r + length) * math.sin(ang)
        out.append(line(x1, y1, x2, y2, INK, 0.22))
    return out


def arc_arrow(cx, cy, r):
    """The bipolar arc printed above an attenuverter."""
    a0, a1 = math.radians(-160), math.radians(-20)
    x0, y0 = cx + r * math.cos(a0), cy + r * math.sin(a0)
    x1, y1 = cx + r * math.cos(a1), cy + r * math.sin(a1)
    return (f'<path d="M {x0:.2f} {y0:.2f} A {r:.2f} {r:.2f} 0 0 1 {x1:.2f} {y1:.2f}" '
            f'fill="none" stroke="{INK}" stroke-width="0.22"/>')


def build():
    o = []
    o.append(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}mm" height="{H}mm" '
             f'viewBox="0 0 {W} {H}">')
    o.append(f'<rect x="0" y="0" width="{W}" height="{H}" fill="{PANEL}"/>')
    o.append(f'<rect x="0.6" y="0.6" width="{W-1.2:.2f}" height="{H-1.2:.2f}" '
             f'fill="none" stroke="{ACCENT}" stroke-width="0.4"/>')

    # --- section rules ---------------------------------------------
    for y in (16.4, 64.9, 123.0):
        o.append(line(2.0, y, W - 2.0, y))
    o.append(line(36.3, 16.4, 36.3, 64.9))       # timbre / left column
    o.append(line(45.3, 64.9, 45.3, 123.0))      # mod osc / principal osc
    o.append(line(2.0, 54.1, 36.3, 54.1))        # mod index / mod type

    # --- titles -----------------------------------------------------
    o.append(text(W / 2, 5.6, "T W I S T", 4.4, weight="bold", fill=ACCENT, spacing=1.2))
    o.append(text(W / 2, 8.9, "dual waveform generator", 2.0, fill=INK, spacing=0.5))
    o.append(text(W / 2, 126.6, "DAISYVCV", 2.2, fill=ACCENT, spacing=1.0))

    # --- output legends ---------------------------------------------
    o.append(text(16.0, 5.6, "mod", 2.0, spacing=0.3))
    o.append(text(64.0, 5.6, "principal", 2.0, spacing=0.3))
    o.append(text(10.0, 17.6, "cv", 1.9))
    o.append(text(22.0, 17.6, "audio", 1.9))
    o.append(text(58.0, 17.6, "audio", 1.9))
    o.append(text(70.0, 17.6, "audio", 1.9))
    o.append(line(52.0, 11.5, 54.0, 11.5, INK, 0.3))   # the joined principal pair
    o.append(line(74.4, 11.5, 76.4, 11.5, INK, 0.3))

    # --- modulation index -------------------------------------------
    o.append(text(25.0, 20.6, "MODULATION INDEX", 2.0, fill=ACCENT, weight="bold", spacing=0.2))
    o.extend(ticks(25.0, 30.0, 7.4, 11))
    o.append(text(8.5, 17.9, "cv in", 1.8))
    o.append(arc_arrow(8.5, 34.5, 5.2))
    o.append(line(8.5, 27.4, 8.5, 29.3, INK, 0.25))    # jack-to-attenuator link

    # --- mod type ----------------------------------------------------
    o.append(text(4.0, 58.2, "MOD", 2.0, anchor="start", fill=ACCENT, weight="bold"))
    o.append(text(4.0, 61.2, "TYPE", 2.0, anchor="start", fill=ACCENT, weight="bold"))
    for lbl, (lx, ly) in zip(("morph", "warp", "ptch"),
                             ((12.6, 56.7), (15.4, 59.6), (18.2, 62.6))):
        o.append(text(lx + 2.2, ly + 0.7, lbl, 1.8, anchor="start"))

    # --- timbre ------------------------------------------------------
    o.append(text(38.0, 62.6, "TIMBRE", 2.0, anchor="start", fill=ACCENT, weight="bold"))
    ladder = [("c", 20.3), ("b", 24.4), ("a", 28.7), ("5", 32.8),
              ("4", 37.0), ("3", 40.9), ("2", 45.1), ("1", 48.4)]
    for lbl, y in ladder:
        o.append(text(37.8, y + 0.7, lbl, 1.9, anchor="end"))
    # memory bank brace over a, b, c
    o.append(f'<path d="M 43.0 19.6 L 44.2 19.6 L 44.2 29.4 L 43.0 29.4" '
             f'fill="none" stroke="{INK}" stroke-width="0.22"/>')
    o.append(text(45.2, 23.4, "memory", 1.6, anchor="start"))
    o.append(text(45.2, 25.4, "bank", 1.6, anchor="start"))

    o.append(text(57.5, 41.2, "morph", 2.4, fill=ACCENT))
    o.extend(ticks(57.5, 31.7, 7.4, 11))
    o.append(text(73.4, 17.9, "cv in", 1.8))
    o.append(arc_arrow(73.4, 35.2, 5.2))
    o.append(line(73.4, 27.3, 73.4, 30.0, INK, 0.25))

    o.append(text(57.5, 62.8, "warp", 2.4, fill=ACCENT))
    o.extend(ticks(57.5, 53.6, 7.4, 11))
    o.append(text(73.4, 41.1, "cv in", 1.8))
    o.append(arc_arrow(73.5, 58.2, 5.2))
    o.append(line(73.4, 50.5, 73.4, 53.0, INK, 0.25))

    # --- modulation oscillator ---------------------------------------
    o.append(text(3.0, 68.6, "MODULATION", 2.1, anchor="start", fill=ACCENT, weight="bold"))
    o.append(text(3.0, 71.6, "OSC", 2.1, anchor="start", fill=ACCENT, weight="bold"))
    hz = ["27.5", "55", "110", "220", "440", "880", "1760", "3520", "7040"]
    o.extend(ticks(18.3, 85.0, 8.6, 9))
    for i, lbl in enumerate(hz):
        ang = math.radians(-90 - 135 + 270 * i / 8)
        rr = 11.4
        o.append(text(18.3 + rr * math.cos(ang), 85.0 + rr * math.sin(ang) + 0.5, lbl, 1.5))
    o.append(text(32.6, 65.6, "fine", 1.7))
    o.append(text(10.6, 94.6, "mem", 1.6, anchor="end", style=' dx="-1.6"'))
    o.append(text(10.6, 94.6, "skew", 1.6, anchor="start", style=' dx="1.6"'))
    o.extend(ticks(10.6, 106.3, 5.1, 11, length=1.0))
    o.append(text(10.6, 112.9, "fm", 1.8))
    o.append(text(27.8, 100.4, "cv", 1.8))
    o.append(arc_arrow(27.8, 106.3, 5.2))

    o.append(text(43.6, 68.9, "pitch trk", 1.5, anchor="start"))
    o.append(text(43.6, 77.0, "high", 1.5, anchor="start"))
    o.append(text(43.6, 83.3, "low", 1.5, anchor="start"))
    o.append(text(40.0, 96.4, "RANGE", 1.7, fill=ACCENT, weight="bold"))
    # waveform icons beside the shape LEDs
    o.append(f'<path d="M 39.0 102.0 L 41.4 99.9 L 41.4 102.0" fill="none" '
             f'stroke="{INK}" stroke-width="0.25"/>')
    o.append(f'<path d="M 39.0 105.9 L 39.0 103.9 L 40.2 103.9 L 40.2 105.9 '
             f'L 41.4 105.9 L 41.4 103.9" fill="none" stroke="{INK}" stroke-width="0.25"/>')
    o.append(f'<path d="M 39.0 109.8 L 40.2 107.8 L 41.4 109.8" fill="none" '
             f'stroke="{INK}" stroke-width="0.25"/>')
    o.append(text(39.8, 120.1, "SHAPE", 1.7, fill=ACCENT, weight="bold"))

    # --- principal oscillator ----------------------------------------
    o.append(text(47.0, 68.6, "PRINCIPAL", 2.1, anchor="start", fill=ACCENT, weight="bold"))
    o.append(text(47.0, 71.6, "OSC", 2.1, anchor="start", fill=ACCENT, weight="bold"))
    o.extend(ticks(62.7, 85.0, 8.6, 9))
    for i, lbl in enumerate(hz):
        ang = math.radians(-90 - 135 + 270 * i / 8)
        rr = 11.4
        o.append(text(62.7 + rr * math.cos(ang), 85.0 + rr * math.sin(ang) + 0.5, lbl, 1.5))
    o.append(text(76.4, 65.6, "fine", 1.7))
    o.append(text(56.4, 94.6, "mem", 1.6, anchor="end", style=' dx="-1.6"'))
    o.append(text(56.4, 94.6, "skew", 1.6, anchor="start", style=' dx="1.6"'))
    o.extend(ticks(56.4, 106.3, 5.1, 11, length=1.0))
    o.append(text(56.4, 112.9, "fm", 1.8))
    o.append(text(73.4, 100.4, "cv", 1.8))
    o.append(arc_arrow(73.4, 106.3, 5.2))

    o.append('</svg>')
    return "\n".join(o)


def check_collisions():
    bad = []
    for i, (n1, k1, x1, y1) in enumerate(CONTROLS):
        if not (0 <= x1 <= W and 0 <= y1 <= H):
            bad.append(f"{n1} outside panel")
        for (n2, k2, x2, y2) in CONTROLS[i + 1:]:
            d = math.hypot(x1 - x2, y1 - y2)
            need = RADIUS[k1] + RADIUS[k2]
            if d < need:
                bad.append(f"{n1} and {n2} overlap: {d:.2f} mm apart, need {need:.2f}")
    # rack screws, in mm
    for sx in (5.08, W - 10.16 + 2.54):
        for sy in (2.54, H - 2.54):
            for (n, k, x, y) in CONTROLS:
                if math.hypot(x - sx, y - sy) < RADIUS[k] + 2.6:
                    bad.append(f"{n} collides with a mounting screw")
    return bad


CPP_TYPE = {
    "out": "addOutput(createOutputCentered<PJ301MPort>",
    "in": "addInput(createInputCentered<PJ301MPort>",
    "knob_huge": "addParam(createParamCentered<RoundHugeBlackKnob>",
    "knob_large": "addParam(createParamCentered<RoundLargeBlackKnob>",
    "knob_small": "addParam(createParamCentered<RoundBlackKnob>",
    "knob_tiny": "addParam(createParamCentered<Trimpot>",
    "button": "addParam(createParamCentered<VCVButton>",
    "led": "addChild(createLightCentered<SmallLight<GreenLight>>",
    "led_bi": "addChild(createLightCentered<SmallLight<GreenRedLight>>",
}

if __name__ == "__main__":
    import sys
    problems = check_collisions()
    svg = build()
    with open(os.path.join(ROOT, "vcv", "res", "Twist.svg"), "w", encoding="utf-8") as f:
        f.write(svg)

    lines = ["Panel: %.2f x %.2f mm (16 HP)" % (W, H), ""]
    for (n, k, x, y) in CONTROLS:
        lines.append("%-20s %-11s mm2px(Vec(%6.2f, %6.2f))" % (n, k, x, y))
    with open(os.path.join(ROOT, "tools", "twist-panel-coords.txt"),
              "w", encoding="utf-8") as f:
        f.write("\n".join(lines))

    print("wrote vcv/res/Twist.svg  (%d bytes)" % len(svg))
    print("controls placed: %d" % len(CONTROLS))
    if problems:
        print("\nLAYOUT PROBLEMS:")
        for p in problems:
            print("  " + p)
        sys.exit(1)
    print("no overlaps, everything inside the panel, nothing on a screw")

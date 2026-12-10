"""Generates the Twist panel SVG and the matching C++ widget coordinates.

Both outputs come from the CONTROLS table below, so the artwork and the
widget placement cannot drift apart.

Layout is derived from the measured Softube 259e panel (see 259e-controls.md
section 7), rescaled from its 0.640 aspect to 16 HP. Positions are in mm.
No Buchla trademarks appear in the output - see section 6.5 of that report.

Rack's SVG renderer (nanosvg) ignores <text>, so lettering is written as outlines
of Arial Bold Italic. Needs fontTools: pip install fonttools

The script fails if any lettering touches a control, a rule, a screw or other
lettering.
"""
import math
import os
import random

from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), os.pardir))

W = 16 * 5.08   # 81.28 mm
H = 128.5

METAL   = 190           # mid grey of a bare-aluminium 200e panel, 0-255
EDGE    = "#8B8C8F"
INK     = "#1C2C6E"     # the 200e's navy silkscreen
GREEN   = "#14602A"
RED     = "#A01818"

FONT = os.environ.get("PANEL_FONT", r"C:\Windows\Fonts\arialbi.ttf")

# name, kind, x, y   (kind drives both the artwork and the C++ widget type)
CONTROLS = [
    # --- outputs row -------------------------------------------------
    ("MOD_CV_OUT",        "out",        10.0,  11.5),
    ("MOD_AUDIO_OUT",     "out",        22.0,  11.5),
    ("PRIN_OUT_1",        "out",        58.0,  11.5),
    ("PRIN_OUT_2",        "out",        70.0,  11.5),

    # --- modulation index (left column, expanded into the freed MIDI cell)
    ("MOD_INDEX_CV",      "in",          8.5,  23.0),
    ("MOD_INDEX_ATTEN",   "knob_tiny",   8.5,  34.5),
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
    ("MORPH_ATTEN",       "knob_tiny",  73.4,  35.2),
    ("WARP",              "knob_large", 57.5,  53.6),
    ("WARP_CV",           "in",         73.4,  46.1),
    ("WARP_ATTEN",        "knob_tiny",  73.5,  58.2),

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

# drawn radius of each Rack component, in mm (from its SVG in Rack's ComponentLibrary)
RADIUS = {
    "out": 4.01, "in": 4.01,
    "knob_huge": 9.12, "knob_large": 6.10, "knob_small": 4.80, "knob_tiny": 3.02,
    "button": 3.05, "led": 1.0, "led_bi": 1.0,
}

SCREWS = [(x, y) for x in (7.62, W - 7.62) for y in (2.54, H - 2.54)]
SCREW_R = 2.54

_font = TTFont(FONT)
_glyphs = _font.getGlyphSet()
_cmap = _font.getBestCmap()
_upem = _font["head"].unitsPerEm

LABELS = []     # (string, x0, y0, x1, y1) of everything lettered, for check_labels()
RULES = []      # (x1, y1, x2, y2) of the section rules


def text(x, y, s, size=1.8, anchor="middle", fill=INK, spacing=0.12):
    """A string as outlines, with its baseline at y."""
    scale = size / _upem
    names = [_cmap[ord(c)] for c in s]
    width = sum(_glyphs[n].width * scale for n in names) + spacing * (len(s) - 1)
    cx = x - {"start": 0.0, "middle": width / 2, "end": width}[anchor]

    pen = SVGPathPen(_glyphs, ntos=lambda v: ("%.3f" % v).rstrip("0").rstrip("."))
    bounds = BoundsPen(_glyphs)
    for n in names:
        m = (scale, 0, 0, -scale, cx, y)
        _glyphs[n].draw(TransformPen(pen, m))
        _glyphs[n].draw(TransformPen(bounds, m))
        cx += _glyphs[n].width * scale + spacing
    LABELS.append((s,) + bounds.bounds)
    return f'<path fill="{fill}" d="{pen.getCommands()}"/>'


def line(x1, y1, x2, y2, col=INK, w=0.22):
    return (f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" '
            f'stroke="{col}" stroke-width="{w}"/>')


def rule(x1, y1, x2, y2):
    RULES.append((x1, y1, x2, y2))
    return line(x1, y1, x2, y2, w=0.2)


def stroke(d, w=0.22):
    return f'<path d="{d}" fill="none" stroke="{INK}" stroke-width="{w}"/>'


def ticks(cx, cy, r, n, sweep=270.0, length=1.2):
    """Scale marks around a knob, centred on 12 o'clock."""
    out = []
    for i in range(n):
        ang = math.radians(-90 - sweep / 2 + sweep * i / (n - 1))
        c, v = math.cos(ang), math.sin(ang)
        out.append(line(cx + r * c, cy + r * v, cx + (r + length) * c, cy + (r + length) * v))
    return out


def arc_arrow(cx, cy, r):
    """The double-headed arc printed above an attenuverter."""
    a = math.radians(40)
    dx, y = r * math.cos(a), cy - r * math.sin(a)
    out = [stroke(f"M {cx-dx:.2f} {y:.2f} A {r:.2f} {r:.2f} 0 0 1 {cx+dx:.2f} {y:.2f}")]
    for side in (-1, 1):
        x = cx + side * dx
        out.append(f'<path fill="{INK}" d="M {x + side*0.45:.2f} {y+0.55:.2f} '
                   f'L {x - side*0.75:.2f} {y+0.1:.2f} L {x + side*0.3:.2f} {y-0.8:.2f} Z"/>')
    return out


def metal():
    """Bare brushed aluminium: a flat grey with a fine vertical grain."""
    def grey(v):
        return "#%02X%02X%02X" % (v, v, v + 1)
    rnd = random.Random(259)
    o = [f'<rect x="0" y="0" width="{W}" height="{H}" fill="{grey(METAL)}"/>']
    x = 0.0
    while x < W:
        w = rnd.uniform(0.12, 0.4)
        y0 = rnd.uniform(-60, H * 0.8)
        y1 = y0 + rnd.uniform(30, 110)
        y0, y1 = max(0, y0), min(H, y1)
        w = min(w, W - x)
        o.append(f'<rect x="{x:.2f}" y="{y0:.1f}" width="{w:.2f}" height="{y1-y0:.1f}" '
                 f'fill="{grey(METAL + rnd.randint(-7, 7))}"/>')
        x += w
    o.append(f'<rect x="0.15" y="0.15" width="{W-0.3:.2f}" height="{H-0.3:.2f}" '
             f'fill="none" stroke="{EDGE}" stroke-width="0.3"/>')
    return o


def build():
    LABELS.clear()
    RULES.clear()
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}mm" height="{H}mm" '
         f'viewBox="0 0 {W} {H}">']
    o += metal()

    # --- section rules ---------------------------------------------
    for y in (16.4, 64.9, 123.0):
        o.append(rule(2.0, y, W - 2.0, y))
    o.append(rule(34.7, 16.4, 34.7, 64.9))       # left column / timbre
    o.append(rule(45.3, 64.9, 45.3, 123.0))      # mod osc / principal osc
    o.append(rule(2.0, 54.1, 34.7, 54.1))        # mod index / mod type

    # --- titles -----------------------------------------------------
    o.append(text(W / 2, 4.4, "Twisted Waveform", 3.2, spacing=0.2))
    o.append(text(W / 2, 126.6, "DAISYVCV", 2.0, spacing=0.8))

    # --- outputs ----------------------------------------------------
    o.append(text(16.0, 6.9, "MOD OUT", 1.6))
    o.append(text(64.0, 6.9, "PRINCIPAL OUT", 1.6))
    o.append(text(5.3, 12.1, "cv", anchor="end"))
    o.append(text(26.6, 12.1, "audio", anchor="start"))
    o.append(line(62.3, 11.5, 65.7, 11.5, w=0.3))      # the joined principal pair

    # --- modulation index -------------------------------------------
    o.append(text(25.0, 20.4, "MOD INDEX", 2.0))
    o += ticks(25.0, 30.0, 6.8, 11)
    o.append(text(8.5, 18.4, "cv in"))
    o += arc_arrow(8.5, 34.5, 4.9)
    o.append(line(8.5, 27.8, 8.5, 29.6))               # jack-to-attenuator link

    # --- mod type ----------------------------------------------------
    o.append(text(3.6, 59.2, "MOD", 2.0, anchor="start"))
    o.append(text(3.6, 61.9, "TYPE", 2.0, anchor="start"))
    for lbl, (lx, ly) in zip(("morph", "warp", "ptch"),
                             ((12.6, 56.7), (15.4, 59.6), (18.2, 62.6))):
        o.append(text(lx + 2.0, ly + 0.6, lbl, anchor="start"))

    # --- timbre ------------------------------------------------------
    ladder = [("c", 20.3), ("b", 24.4), ("a", 28.7), ("5", 32.8),
              ("4", 37.0), ("3", 40.9), ("2", 45.1), ("1", 48.4)]
    for lbl, y in ladder:
        o.append(text(38.2, y + 0.6, lbl, 1.9))
    # memory bank brace over a, b, c
    o.append(stroke("M 42.8 19.6 L 44.0 19.6 L 44.0 29.4 L 42.8 29.4"))
    o.append(text(44.8, 22.2, "memory", 1.6, anchor="start"))
    o.append(text(44.8, 24.3, "bank", 1.6, anchor="start"))
    o.append(text(38.4, 59.9, "green", 1.5, fill=GREEN))
    o.append(text(45.4, 59.9, "red", 1.5, fill=RED))
    o.append(text(41.9, 63.2, "TIMBRE", 2.0))

    o.append(text(57.5, 41.3, "morph", 2.2))
    o += ticks(57.5, 31.7, 6.8, 11)
    o.append(text(73.4, 18.4, "cv in"))
    o += arc_arrow(73.4, 35.2, 4.9)
    o.append(line(73.4, 27.7, 73.4, 30.3))

    o.append(text(57.5, 63.0, "warp", 2.2))
    o += ticks(57.5, 53.6, 6.8, 11)
    o.append(text(73.4, 41.5, "cv in"))
    o += arc_arrow(73.5, 58.2, 4.9)
    o.append(line(73.4, 50.9, 73.4, 53.3))

    # --- the two oscillators -------------------------------------------
    hz = ["27.5", "55", "110", "220", "440", "880", "1760", "3520", "7040"]
    for name, hx, cx, fine_x, fm_x, fm_jack, cv_x, cv_jack in (
            ("MODULATION", 3.0, 18.3, 32.6, 10.6, 10.6, 27.8, 27.6),
            ("PRINCIPAL", 47.0, 62.7, 76.4, 56.4, 56.2, 73.4, 73.4)):
        o.append(text(hx, 68.2, name, 1.9, anchor="start"))
        o.append(text(hx, 70.8, "OSC", 1.9, anchor="start"))
        o.append(text(fine_x, 74.4, "fine", 1.6))
        o += ticks(cx, 85.0, 9.5, 9, length=1.0)
        for i, lbl in enumerate(hz):
            ang = math.radians(-90 - 135 + 270 * i / 8)
            o.append(text(cx + 12.7 * math.cos(ang), 85.0 + 12.2 * math.sin(ang) + 0.5,
                          lbl, 1.5, spacing=0.05))
        o.append(text(fm_jack - 1.9, 98.2, "mem", 1.6, anchor="end"))
        o.append(text(fm_jack + 2.0, 98.2, "skew", 1.6, anchor="start"))
        o += ticks(fm_x, 106.3, 5.2, 11, length=0.9)
        o += arc_arrow(cv_x, 106.3, 5.9)
        for jack, lbl in ((fm_jack, "fm"), (cv_jack, "cv")):
            o.append(text(jack - 4.7, 117.7, lbl, anchor="end"))
            o.append(text(jack - 4.7, 119.9, "in", anchor="end"))

    # --- range and shape ------------------------------------------------
    o.append(text(39.8, 71.3, "pitch", 1.5))
    o.append(text(39.8, 73.4, "track", 1.5))
    o.append(text(39.8, 79.3, "high", 1.5))
    o.append(text(39.8, 85.3, "low", 1.5))
    o.append(text(40.0, 96.6, "RANGE", 1.8))
    # waveform icons beside the shape LEDs
    o.append(stroke("M 39.0 102.0 L 41.4 99.9 L 41.4 102.0", 0.25))
    o.append(stroke("M 39.0 105.9 L 39.0 103.9 L 40.2 103.9 L 40.2 105.9 "
                    "L 41.4 105.9 L 41.4 103.9", 0.25))
    o.append(stroke("M 39.0 109.8 L 40.2 107.8 L 41.4 109.8", 0.25))
    o.append(text(39.8, 120.3, "SHAPE", 1.8))

    o.append('</svg>')
    return "\n".join(o)


def check_collisions():
    bad = []
    for i, (n1, k1, x1, y1) in enumerate(CONTROLS):
        r1 = RADIUS[k1]
        if not (r1 <= x1 <= W - r1 and r1 <= y1 <= H - r1):
            bad.append(f"{n1} outside panel")
        for (n2, k2, x2, y2) in CONTROLS[i + 1:]:
            d = math.hypot(x1 - x2, y1 - y2)
            need = r1 + RADIUS[k2]
            if d < need:
                bad.append(f"{n1} and {n2} overlap: {d:.2f} mm apart, need {need:.2f}")
        for sx, sy in SCREWS:
            if math.hypot(x1 - sx, y1 - sy) < r1 + SCREW_R:
                bad.append(f"{n1} collides with a mounting screw")
        for rx1, ry1, rx2, ry2 in RULES:
            if box_gap((rx1, ry1, rx2, ry2), x1, y1) < r1:
                bad.append(f"{n1} sits on a section rule")
    return bad


def box_gap(box, x, y):
    """Distance from a point to a rectangle."""
    x0, y0, x1, y1 = box
    return math.hypot(max(x0 - x, 0, x - x1), max(y0 - y, 0, y - y1))


def check_labels():
    """Run after build(): lettering against controls, rules, screws and other lettering."""
    GAP = 0.2
    bad = []
    for i, (s, x0, y0, x1, y1) in enumerate(LABELS):
        box = (x0, y0, x1, y1)
        if x0 < 0.6 or y0 < 0.6 or x1 > W - 0.6 or y1 > H - 0.6:
            bad.append(f"'{s}' outside panel")
        for n, k, x, y in CONTROLS:
            gap = box_gap(box, x, y) - RADIUS[k]
            if gap < GAP:
                bad.append(f"'{s}' touches {n} ({gap:.2f} mm)")
        for x, y in SCREWS:
            if box_gap(box, x, y) - SCREW_R < GAP:
                bad.append(f"'{s}' touches a mounting screw")
        for s2, a0, b0, a1, b1 in LABELS[i + 1:]:
            if x0 < a1 + GAP and a0 < x1 + GAP and y0 < b1 + GAP and b0 < y1 + GAP:
                bad.append(f"'{s}' touches '{s2}'")
        for a0, b0, a1, b1 in RULES:
            if x0 < a1 + GAP and a0 < x1 + GAP and y0 < b1 + GAP and b0 < y1 + GAP:
                bad.append(f"'{s}' touches a section rule")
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
    svg = build()
    problems = check_collisions() + check_labels()
    with open(os.path.join(ROOT, "vcv", "res", "Twist.svg"), "w", encoding="utf-8", newline="\n") as f:
        f.write(svg)

    lines = ["Panel: %.2f x %.2f mm (16 HP)" % (W, H), ""]
    for (n, k, x, y) in CONTROLS:
        lines.append("%-20s %-11s mm2px(Vec(%6.2f, %6.2f))" % (n, k, x, y))
    with open(os.path.join(ROOT, "tools", "twist-panel-coords.txt"),
              "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))

    print("wrote vcv/res/Twist.svg  (%d bytes)" % len(svg))
    print("controls placed: %d" % len(CONTROLS))
    if problems:
        print("\nLAYOUT PROBLEMS:")
        for p in problems:
            print("  " + p)
        sys.exit(1)
    print("no overlaps, everything inside the panel, nothing on a screw or a rule")

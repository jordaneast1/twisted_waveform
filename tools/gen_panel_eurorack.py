"""Generates the eurorack panel: res/Panel.svg and src/PanelLayout.hpp in vcv_eurorack.

Both come from the CONTROLS table below, so the artwork and the widgets cannot
drift apart. The drawing and checking functions are the ones in gen_panel.py.

The controls are those of the eurorack hardware (daisy/panel_eurorack.cpp and
the schematic). The layout stays as close to the original panel as it can.

Needs fontTools: pip install fonttools
"""
import math
import os
import sys

import gen_panel as gp
from gen_panel import (GREEN, H, RED, ROOT, W, arc_arrow, line, metal, rule, text, ticks)

OUT = os.path.join(ROOT, "vcv_eurorack")

# Where things are on the original panel (gen_panel.py), except in the middle:
# the OLED stands upright on the left, over the timbre and mod type buttons, and
# the mod index, morph and warp are three matching columns.
SPLIT_X = 33.4          # OLED column / timbre

# The lit area of a 0.96" 128x64 OLED (Adafruit 326), life size and upright, in
# a slightly larger window.
OLED_W, OLED_H = 10.86, 21.74
OLED_X, OLED_Y = 12.72, 20.2
BEZEL = 1.6

# Clear space each side of the window, in mm.
OLED_GAP_LEFT, OLED_GAP_RIGHT = 0.5, 10.0
OLED_MID = OLED_X + OLED_W / 2

# The columns: knob, then CV jack, then attenuverter.
INDEX_X, MORPH_X, WARP_X = 41.4, 56.4, 71.4
KNOB_Y, JACK_Y, AMT_Y = 26.6, 45.4, 57.4
LED_DX = 6.0            # the morph LEDs, either side of its name

GREEN_X, RED_X, TYPE_X = OLED_MID - 8.95, OLED_MID - 1.95, OLED_MID + 8.95

# title x, coarse, fine, fm knob, fm jack, cv knob, cv jack
OSCS = [("MOD",  "MODULATION", 3.0,  18.3, 32.6, 10.6, 10.6, 27.8, 27.6),
        ("PRIN", "PRINCIPAL",  47.0, 62.7, 76.4, 56.4, 56.2, 73.4, 73.4)]
OSC_Y = 85.0

CONTROLS = [
    ("MOD_CV_OUT",    "out",        10.0, 11.5),
    ("MOD_AUDIO_OUT", "out",        22.0, 11.5),
    ("PRIN_OUT_1",    "out",        58.0, 11.5),
    ("PRIN_OUT_2",    "out",        70.0, 11.5),

    ("GREEN_TABLE",   "button",     GREEN_X, 51.6),
    ("RED_TABLE",     "button",     RED_X, 51.6),
    ("MOD_TYPE",      "button",     TYPE_X, 51.6),
    ("RANGE",         "button",     40.0, 91.0),
    ("SHAPE",         "button",     39.8, 114.7),

    ("MOD_INDEX",     "knob_large", INDEX_X, KNOB_Y),
    ("MOD_INDEX_IN",  "in",         INDEX_X, JACK_Y),
    ("MOD_INDEX_AMT", "knob_tiny",  INDEX_X, AMT_Y),
    ("MORPH",         "knob_large", MORPH_X, KNOB_Y),
    ("MORPH_IN",      "in",         MORPH_X, JACK_Y),
    ("MORPH_AMT",     "knob_tiny",  MORPH_X, AMT_Y),
    ("WARP",          "knob_large", WARP_X, KNOB_Y),
    ("WARP_IN",       "in",         WARP_X, JACK_Y),
    ("WARP_AMT",      "knob_tiny",  WARP_X, AMT_Y),

    ("LED_MORPH_GREEN", "led",      MORPH_X - LED_DX, 36.6),
    ("LED_MORPH_RED",   "led",      MORPH_X + LED_DX, 36.6),
    ("LED_MOD_OSC",     "led",      18.5, 69.5),
]
for osc, _, _, coarse, fine, fm, fm_in, cv, cv_in in OSCS:
    CONTROLS += [
        (osc + "_COARSE", "knob_huge",  coarse, OSC_Y),
        (osc + "_FINE",   "knob_tiny",  fine,   69.1),
        (osc + "_FM",     "knob_small", fm,     106.3),
        (osc + "_FM_IN",  "in",         fm_in,  118.1),
        (osc + "_CV_AMT", "knob_small", cv,     106.3),
        (osc + "_CV_IN",  "in",         cv_in,  118.1),
    ]


def attenuated_jack(x, jack_y, knob_y):
    """A CV jack over its attenuverter."""
    return [text(x, jack_y - 4.6, "cv in"), *arc_arrow(x, knob_y, 4.9),
            line(x, jack_y + 4.8, x, knob_y - 5.0)]


def build():
    gp.LABELS.clear()
    gp.RULES.clear()
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}mm" height="{H}mm" '
         f'viewBox="0 0 {W} {H}">']
    o += metal()

    # --- section rules and titles ------------------------------------------
    for y in (16.4, 64.9, 123.0):
        o.append(rule(2.0, y, W - 2.0, y))
    o.append(rule(SPLIT_X, 16.4, SPLIT_X, 64.9))
    o.append(rule(45.3, 64.9, 45.3, 123.0))
    o.append(text(W / 2, 4.4, "Twisted Waveform", 3.2, spacing=0.2))
    o.append(text(W / 2, 126.6, "DAISYVCV", 2.0, spacing=0.8))

    # --- outputs -------------------------------------------------------------
    o.append(text(16.0, 6.9, "MOD OUT", 1.6))
    o.append(text(64.0, 6.9, "PRINCIPAL OUT", 1.6))
    o.append(text(5.3, 12.1, "cv", anchor="end"))
    o.append(text(26.6, 12.1, "audio", anchor="start"))
    o.append(line(62.3, 11.5, 65.7, 11.5, w=0.3))

    # --- the OLED's window, which the module draws into, and its buttons -----
    o.append(f'<rect x="{OLED_X-BEZEL:.2f}" y="{OLED_Y-BEZEL:.2f}" width="{OLED_W+2*BEZEL:.2f}" '
             f'height="{OLED_H+2*BEZEL:.2f}" rx="0.6" fill="#08080A"/>')
    o.append(text(GREEN_X - 0.2, 56.9, "green", 1.5, fill=GREEN))
    o.append(text(RED_X + 0.2, 56.9, "red", 1.5, fill=RED))
    o.append(text((GREEN_X + RED_X) / 2, 60.6, "TIMBRE", 2.0))
    o.append(text(TYPE_X, 56.9, "MOD", 1.8))
    o.append(text(TYPE_X, 59.3, "TYPE", 1.8))
    o.append(text(40.0, 96.6, "RANGE", 1.8))
    o.append(text(39.8, 120.3, "SHAPE", 1.8))

    # --- modulation index, morph and warp ----------------------------------------
    for x, lbl in ((INDEX_X, "mod index"), (MORPH_X, "morph"), (WARP_X, "warp")):
        o += ticks(x, KNOB_Y, 6.6, 11, length=0.8)
        o.append(text(x, 37.3, lbl, 2.0))
        o += attenuated_jack(x, JACK_Y, AMT_Y)

    # --- the two oscillators -----------------------------------------------------
    hz = ["27.5", "55", "110", "220", "440", "880", "1760", "3520", "7040"]
    for _, name, hx, cx, fine, fm, fm_in, cv, cv_in in OSCS:
        o.append(text(hx, 68.2, name, 1.9, anchor="start"))
        o.append(text(hx, 70.8, "OSC", 1.9, anchor="start"))
        o.append(text(fine, 74.4, "fine", 1.6))
        o += ticks(cx, OSC_Y, 9.5, 9, length=1.0)
        for i, lbl in enumerate(hz):
            ang = math.radians(-90 - 135 + 270 * i / 8)
            o.append(text(cx + 12.7 * math.cos(ang), OSC_Y + 12.2 * math.sin(ang) + 0.5,
                          lbl, 1.5, spacing=0.05))
        o.append(text(fm, 98.4, "mem skew", 1.6))
        o += ticks(fm, 106.3, 5.2, 11, length=0.9)
        o += arc_arrow(cv, 106.3, 5.9)
        for jack, lbl in ((fm_in, "fm"), (cv_in, "cv")):
            o.append(text(jack - 4.7, 117.7, lbl, anchor="end"))
            o.append(text(jack - 4.7, 119.9, "in", anchor="end"))

    o.append("</svg>")
    return "\n".join(o)


def check_oled():
    x0, x1 = OLED_X - BEZEL, OLED_X + OLED_W + BEZEL
    y0, y1 = OLED_Y - BEZEL, OLED_Y + OLED_H + BEZEL
    bad = []
    for n, k, x, y in CONTROLS:
        r = gp.RADIUS[k]
        if gp.box_gap((x0, y0, x1, y1), x, y) < r:
            bad.append(f"{n} covers the OLED")
        elif y0 < y + r and y - r < y1:         # beside it
            if x < x0 and x0 - (x + r) < OLED_GAP_LEFT - 1e-6:
                bad.append(f"{n} is too close to the OLED's left")
            if x > x1 and (x - r) - x1 < OLED_GAP_RIGHT - 1e-6:
                bad.append(f"{n} is too close to the OLED's right ({x - r - x1:.2f} mm)")
    return bad


def layout_header():
    o = ["// Generated by tools/gen_panel_eurorack.py along with res/Panel.svg. Don't edit.",
         "#pragma once", "", "// Centres of the controls, in mm.", "namespace layout {"]
    o += [f"static const rack::math::Vec {n}({x:.2f}f, {y:.2f}f);" for n, _, x, y in CONTROLS]
    o += ["", "// The OLED's lit area: top left corner and size, in mm.",
          f"static const rack::math::Vec OLED_POS({OLED_X:.2f}f, {OLED_Y:.2f}f);",
          f"static const rack::math::Vec OLED_SIZE({OLED_W:.2f}f, {OLED_H:.2f}f);",
          "} // namespace layout", ""]
    return "\n".join(o)


if __name__ == "__main__":
    gp.CONTROLS = CONTROLS
    gp.RADIUS = dict(gp.RADIUS, led=1.5)    # MediumLight
    svg = build()
    problems = gp.check_collisions() + gp.check_labels() + check_oled()
    for path, content in (("res/Panel.svg", svg), ("src/PanelLayout.hpp", layout_header())):
        with open(os.path.join(OUT, path), "w", encoding="utf-8", newline="\n") as f:
            f.write(content)
    print("wrote vcv_eurorack/res/Panel.svg and vcv_eurorack/src/PanelLayout.hpp")
    if problems:
        print("\nLAYOUT PROBLEMS:")
        for p in problems:
            print("  " + p)
        sys.exit(1)
    print("no overlaps, everything inside the panel, nothing on a screw or a rule")

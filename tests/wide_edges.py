#!/usr/bin/env python3
"""Checks a frame of the flight in a 16:9 window (a BMP that --shots wrote)
for the wide view: tests/CMakeLists.txt, the widescreen tests.

    tests/wide_edges.py on|off WORK

on: the margins the wide view adds at each side of the console's 320
columns (tests/picture.py) show the world, as the middle does: in the rows
above the HUD, almost no pixel of either margin is black.
off (the widescreen setting off): the flight keeps the console's 4:3, so
the window's columns left and right of the picture are black bars.
"""

import glob
import os
import sys

from picture import place
from radar_edges import load


def black(c):
    return sum(c) < 24


def main():
    mode, work = sys.argv[1], sys.argv[2]
    shots = sorted(glob.glob(os.path.join(work, "shots", "*.bmp")))
    if not shots:
        sys.exit("wide_edges: no frame in " + work)
    w, h, px = load(shots[-1])
    rows = range(place(w, h)[0](0, 16)[1], place(w, h)[0](0, 140)[1], 4)

    if mode == "on":
        at, m = place(w, h)
        if m == 0:
            sys.exit(f"{w}x{h}: no wide margin")
        for name, x0, x1 in (("left", -m, -2), ("right", 322, 320 + m)):
            cols = range(at(x0, 0)[0], at(x1, 0)[0], 3)
            px_all = [px(x, y) for x in cols for y in rows]
            dark = sum(black(c) for c in px_all) / len(px_all)
            print(f"{w}x{h}: {dark:.1%} of the {name} margin is black")
            if dark > 0.02:
                sys.exit(1)
    else:
        at, _ = place(w, h, wide=False)
        left, right = at(0, 0)[0], at(320, 0)[0]
        if left < 8:
            sys.exit(f"{w}x{h}: no room for bars")
        bars = [px(x, y) for x in list(range(0, left - 1, 3)) + list(range(right + 1, w, 3)) for y in rows]
        lit = sum(not black(c) for c in bars)
        print(f"{w}x{h}: {lit} of {len(bars)} pixels of the bars are lit")
        if lit:
            sys.exit(1)


if __name__ == "__main__":
    main()

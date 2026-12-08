#!/usr/bin/env python3
"""Checks a frame of the flight (a BMP that --shots wrote) for the wide view
and the picture's shape: tests/CMakeLists.txt, the widescreen tests.

    tests/wide_edges.py on|off WORK

on: in a window wider than 4:3 the margins the wide view adds at each side
of the console's 320 columns, and in one narrower the rows it adds above
and below its 240 (tests/picture.py), show the world, as the middle does:
sky, clouds, haze and ground, almost no pixel of any margin black.
off (the widescreen setting off): the flight keeps the console's 4:3.
Either way, the window outside the picture (the bars beside a 4:3 picture,
or above and below it in a window narrower than 4:3) is black.
"""

import sys

from picture import place, rows
from radar_edges import newest


def black(c):
    return sum(c) < 24


def main():
    mode, work = sys.argv[1], sys.argv[2]
    w, h, px = newest(work)
    at, m = place(w, h, wide=(mode == "on"))
    r = rows(w, h, wide=(mode == "on"))
    lines = range(at(0, 0)[1], at(0, 240)[1] - 1, 4)
    checked = False

    if m:
        for name, x0, x1 in (("left", -m, -2), ("right", 322, 320 + m)):
            cols = range(at(x0, 0)[0], at(x1, 0)[0], 3)
            seen = [px(x, y) for x in cols for y in lines]
            dark = sum(black(c) for c in seen) / len(seen)
            print(f"{w}x{h}: {dark:.1%} of the {name} margin is black")
            if dark > 0.02:
                sys.exit(1)
        checked = True

    if r:
        cols = range(at(0, 0)[0], at(320, 0)[0] - 1, 3)
        for name, y0, y1 in (("top", -r, -2), ("bottom", 242, 240 + r)):
            seen = [px(x, y) for x in cols for y in range(at(0, y0)[1], at(0, y1)[1], 4)]
            dark = sum(black(c) for c in seen) / len(seen)
            print(f"{w}x{h}: {dark:.1%} of the {name} rows are black")
            if dark > 0.02:
                sys.exit(1)
        checked = True

    (left, top), (right, bottom) = at(-m, -r), at(320 + m, 240 + r)
    bars = [(x, y) for x in range(0, w, 3) for y in range(0, h, 3)
            if x < left - 1 or x > right + 1 or y < top - 1 or y > bottom + 1]
    if bars:
        lit = sum(not black(px(x, y)) for x, y in bars)
        print(f"{w}x{h}: {lit} of {len(bars)} pixels of the bars are lit")
        if lit:
            sys.exit(1)
        checked = True

    if not checked:
        sys.exit(f"{w}x{h}: neither margins nor bars to check")


if __name__ == "__main__":
    main()

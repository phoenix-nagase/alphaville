#!/usr/bin/env python3
"""Checks a frame of the flight in a wide or tall window (a BMP that --shots
wrote) for where the HUD's corner elements are: tests/CMakeLists.txt, the
hud tests.

    tests/hud_edges.py center|edges WORK

center: the fuel (top left) and the damage display's label (bottom right)
are where the console draws them, around its 320 by 240 in the middle.
edges (hud=edges): they are in the window's corners, moved by the wide
view's margin or rows (tests/picture.py), and the radar, moved with them to
the bottom left, still has its frame meeting its square
(tests/radar_edges.py).
"""

import sys

from picture import place, rows
from radar_edges import check, kind, newest

# The console's places: x0, y0, x1, y1, and the corner each keeps to.
ELEMENTS = {
    "fuel": (25, 14, 84, 29, -1, -1),
    "damage label": (232, 177, 264, 183, 1, 1),
}


def main():
    mode, work = sys.argv[1], sys.argv[2]
    w, h, px = newest(work)
    at, m = place(w, h)
    r = rows(w, h)
    failed = False

    def green(x0, y0, x1, y1):
        a, b = at(x0, y0), at(x1, y1)
        return sum(kind(px(x, y)) == "G" for x in range(a[0], b[0], 2) for y in range(a[1], b[1], 2))

    def samples(x0, y0, x1, y1):
        a, b = at(x0, y0), at(x1, y1)
        return len(range(a[0], b[0], 2)) * len(range(a[1], b[1], 2))

    for name, (x0, y0, x1, y1, sx, sy) in ELEMENTS.items():
        console = green(x0, y0, x1, y1)
        edge = green(x0 + sx * m, y0 + sy * r, x1 + sx * m, y1 + sy * r)
        want, other = (edge, console) if mode == "edges" else (console, edge)
        print(f"{w}x{h}: the {name}: {console} green pixels at the console's place, {edge} in the corner")
        # an element's glyphs cover an eighth of its box or more, at any scale
        if want < samples(x0, y0, x1, y1) // 8 or other > want // 4:
            print(f"{w}x{h}: the {name} is not where hud={mode} puts it")
            failed = True

    if mode == "edges" and not check(w, h, px, -m, r):
        failed = True
    if failed:
        sys.exit(1)


if __name__ == "__main__":
    main()

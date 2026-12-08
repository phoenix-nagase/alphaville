#!/usr/bin/env python3
"""Checks a frame of the flight in a 16:9 window (a BMP that --shots wrote)
for where the HUD's side elements are: tests/CMakeLists.txt, the hud tests.

    tests/hud_edges.py center|edges WORK

center: the fuel (top left) and the damage display's label (bottom right)
are where the console draws them, around its 320 columns in the middle.
edges (hud=edges): they are at the window's sides, moved by the wide view's
margin (tests/picture.py), and the radar, moved with them to the bottom
left, still has its frame meeting its square (tests/radar_edges.py).
"""

import sys

from picture import place
from radar_edges import check, kind, newest

# The console's places: x0, y0, x1, y1, and the side each keeps to.
ELEMENTS = {
    "fuel": (25, 14, 84, 29, -1),
    "damage label": (232, 177, 264, 183, 1),
}


def main():
    mode, work = sys.argv[1], sys.argv[2]
    w, h, px = newest(work)
    at, m = place(w, h)
    failed = False

    def green(x0, y0, x1, y1):
        a, b = at(x0, y0), at(x1, y1)
        return sum(kind(px(x, y)) == "G" for x in range(a[0], b[0], 2) for y in range(a[1], b[1], 2))

    for name, (x0, y0, x1, y1, side) in ELEMENTS.items():
        console = green(x0, y0, x1, y1)
        edge = green(x0 + side * m, y0, x1 + side * m, y1)
        want, other = (edge, console) if mode == "edges" else (console, edge)
        print(f"{w}x{h}: the {name}: {console} green pixels at the console's place, {edge} at the side")
        if want < 200 or other > want // 4:
            print(f"{w}x{h}: the {name} is not where hud={mode} puts it")
            failed = True

    if mode == "edges" and not check(w, h, px, -m):
        failed = True
    if failed:
        sys.exit(1)


if __name__ == "__main__":
    main()

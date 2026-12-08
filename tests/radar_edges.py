#!/usr/bin/env python3
"""Checks a frame of the flight (a BMP that --shots wrote) for the radar's
frame meeting its dark square: tests/CMakeLists.txt, the radar-WxH tests.

    tests/radar_edges.py WORK

The newest BMP in WORK/shots is read. The 320x240 picture lies in the window
as tests/picture.py places it: kept to its shape, with the wide view's
margins in a window wider than 4:3. The radar is a dark see-through square at 9
to 81 (x) and 157 to 229 (y) inside a green frame drawn at 8, 82, 156 and
230, with its cross at 45. Across row 200 the pixels from the frame's left
side to its right must be green, dark, green, dark, green: nothing between
the square and the frame. Down columns 11 and 79, from row 200, the dark
square must reach the frame's bottom side.
"""

import glob
import os
import re
import struct
import sys

from picture import place


def load(path):
    d = open(path, "rb").read()
    off = struct.unpack_from("<I", d, 10)[0]
    w, h = struct.unpack_from("<ii", d, 18)
    bottom_up = h > 0
    h = abs(h)

    def px(x, y):
        sy = h - 1 - y if bottom_up else y
        i = off + (sy * w + x) * 4
        return d[i + 2], d[i + 1], d[i]

    return w, h, px


def kind(c):
    # Green counts by its lead over red and blue, so that a pixel the
    # window's scaling blends from the frame and the square stays frame.
    r, g, b = c
    if g - max(r, b) > 50:
        return "G"
    if r + g + b < 200:
        return "d"
    return "."


def newest(work):
    shots = sorted(glob.glob(os.path.join(work, "shots", "*.bmp")))
    if not shots:
        sys.exit("no frame in " + work)
    return load(shots[-1])


def check(w, h, px, shift=0, shift_y=0):
    """Whether the radar, moved shift of the console's columns and shift_y of
    its rows, has its frame meeting its square; prints what is wrong."""
    place_at, _ = place(w, h)

    def at(x, y):
        return place_at(x + shift, y + shift_y)

    failed = False

    y = at(0, 200.5)[1]
    row = "".join(kind(px(x, y)) for x in range(at(4, 0)[0], at(88, 0)[0]))
    inside = row[row.index("G"):row.rindex("G") + 1]
    if not re.fullmatch(r"G+d+G+d+G+", inside):
        print(f"{w}x{h}: row 200 is {inside!r}, not frame, square, cross, square, frame")
        failed = True

    for nx in (11, 79):
        x = at(nx + 0.5, 0)[0]
        col = "".join(kind(px(x, y)) for y in range(at(0, 200)[1], at(0, 236)[1]))
        if not re.match(r"d+G+\.", col):
            print(f"{w}x{h}: column {nx} from row 200 is {col!r}, not square then frame")
            failed = True

    if not failed:
        print(f"{w}x{h}: the radar's frame meets its square")
    return not failed


def main():
    w, h, px = newest(sys.argv[1])
    if not check(w, h, px):
        sys.exit(1)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Checks the sky in a wide or tall view while the aircraft rolls (the
sky-wide, sky-tall and sky-climb tests, tests/CMakeLists.txt): mission 1's
flight rolled right and back (tests/scripts/sky-roll.txt), or climbing and
then rolled (sky-climb.txt), in a window not 4:3, its frames traced
(--trace-motion, WORK/motion.txt). In every frame drawn:

  - the shaded band's bottom row (the sky's part SKY_BOTTOM, flt_main.c)
    on the line of the horizon's band of clouds, whose lower edge is the
    same row: each corner of the clouds within LINE of a pixel of it. A
    wide view moved the shaded band's corners past the display straight
    out by the margins, which turned its rows toward level as the aircraft
    rolled, far off the clouds at the window's sides (the clouds, a
    texture, are not widened);
  - each of the shaded band's rows reaching past the view at both ends
    (the console's 320 columns and the margins, 240 rows): its ends were
    the console's 205 pixels from the middle, inside a wide view's margins
    once turned;
  - the flat top's far row (SKY_LOW: the sky's top colour from the
    shaded band up) past every corner of the view, columns and rows, from
    the horizon: past it is the clear colour, which showed as a flat
    ceiling at the top of a tall view, and of a wide one rolled, once the
    view's corner reached further from the middle than the row;
  - the aircraft rolled: the rows at a slope of ROLLED or more in some
    frames.

    tests/sky_wide.py WIDTHxHEIGHT WORK
"""

import math
import os
import sys

LINE = 0.25     # of a pixel
ROLLED = 0.15   # the rows' slope, some 9 degrees
ROWS = ("1", "9", "a", "b")  # SKY_TOP, SKY_LOW, SKY_BOTTOM, SKY_FOG
BAND = range(0x10, 0x20)     # SKY_BAND's quads: corners 2 and 3 on its lower edge


def frames(path):
    """Each frame's corners of the sky: {object: {vertex: (x, y)}}"""
    frame = None
    for line in open(path, errors="replace"):
        if line.startswith("S "):
            if frame:
                yield frame
            frame = {}
            continue
        if not line.startswith("P ") or frame is None:
            continue
        t = line.split()
        for i in range(int(t[5])):
            x, y, ident = t[6 + 3 * i:9 + 3 * i]
            parts = ident.split(":")
            if len(parts) == 3 and parts[0] == "1":
                frame.setdefault(parts[1], {})[parts[2]] = (float(x), float(y))
    if frame:
        yield frame


def main(argv):
    w, h = (int(v) for v in argv[1].split("x"))
    work = argv[2]
    # PsyCross's margins (GR_FillMargin): the view's columns past the console's 320
    margin = max(0, math.ceil((320 * (w / h) * 0.75 - 320) / 2))
    left, right = -margin, 320 + margin
    # and its rows above and below the console's 240 in a window taller than 4:3 (GR_FillRows)
    rows = max(0, -(-(240 * h * 4 - 240 * w * 3) // (w * 3 * 2)))
    above, below = -rows, 240 + rows
    corners = [(left, above), (right, above), (left, below), (right, below)]
    failures = []
    seen = rolled = 0
    worst_line = 0.0
    short = 0
    ceiling = 0     # frames with a corner of the view past the flat top's far row
    deepest = 0.0   # how far past it, in pixels
    for f in frames(os.path.join(work, "motion.txt")):
        bottom = f.get("a", {})
        if "0" not in bottom or "1" not in bottom:
            continue
        seen += 1
        (x0, y0), (x1, y1) = bottom["0"], bottom["1"]
        length = math.hypot(x1 - x0, y1 - y0)
        if abs(y1 - y0) >= ROLLED * abs(x1 - x0):
            rolled += 1
        for o in BAND:
            for v in ("2", "3"):
                p = f.get(f"{o:x}", {}).get(v)
                if p:
                    d = abs((x1 - x0) * (y0 - p[1]) - (x0 - p[0]) * (y1 - y0)) / length
                    worst_line = max(worst_line, d)
        for row in ROWS:
            ends = f.get(row, {})
            if "0" not in ends or "1" not in ends:
                continue
            for x, y in (ends["0"], ends["1"]):
                if left <= x <= right and above <= y <= below:
                    short += 1
        far = f.get("9", {})
        if "0" in far and "1" in far:
            (fx0, fy0), (fx1, fy1) = far["0"], far["1"]
            flen = math.hypot(fx1 - fx0, fy1 - fy0)

            def side(p):
                return ((fx1 - fx0) * (p[1] - fy0) - (fy1 - fy0) * (p[0] - fx0)) / flen

            horizon = side(((x0 + x1) / 2, (y0 + y1) / 2))
            past = [-side(c) if horizon > 0 else side(c) for c in corners]
            if max(past) > 0:
                ceiling += 1
                deepest = max(deepest, max(past))
    print(f"sky-wide: {w}x{h} (margins {margin}, rows {rows}): {seen} frames, {rolled} rolled; the clouds' lower edge up to "
          f"{worst_line:.3f} of a pixel off the shaded band's bottom row; {short} row ends inside the view; "
          f"{ceiling} frames with a corner of the view past the flat top (by up to {deepest:.1f} pixels)")
    if seen < 60:
        failures.append(f"{seen} frames of the sky traced, too few")
    if rolled < 20:
        failures.append(f"{rolled} frames rolled to a slope of {ROLLED}, too few")
    if worst_line > LINE:
        failures.append(f"the clouds' lower edge {worst_line:.3f} of a pixel off the shaded band's row, more than {LINE}")
    if short:
        failures.append(f"{short} ends of the shaded band's rows inside the view")
    if ceiling:
        failures.append(f"{ceiling} frames with a corner of the view past the flat top's far row, the clear colour there")
    for f in failures:
        print("sky-wide: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

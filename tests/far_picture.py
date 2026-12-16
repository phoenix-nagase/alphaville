#!/usr/bin/env python3
"""Checks that a far texture is mipmapped, not the nearest texel (mipmapping=on,
the default; docs/settings.md): the far-picture test, tests/CMakeLists.txt.
Mission 16's flight, level along its canyon over the river, in a 1280x960
window, a frame every half second, twice: with mipmapping=off (WORK/shots)
and with the default (WORK/baseline-shots).

The river's texture is a few bright texels among undrawn ones. Seen along
its plane a pixel covers tens of them down and less than one across: the
nearest texel is a bright line a pixel high wherever a row of pixels
happens on a bright texel, other rows each frame. Averaged, a pixel is the
share of bright texels it covers, and the lines are gone.

Under the river's texels the game's background colour, as on the console:
its drawing environment fills the screen with it first (SetDrawEnv's isbg,
mission 16's dark green), so that the water's undrawn texels show it, not
what an earlier frame left there. In both runs at least FILLED of the box's
pixels are that colour (BACKGROUND, within a few shades) in every frame.

Counted in the frames from 3.5 seconds on, in the picture's middle below
the horizon (the river and the canyon's foot; the HUD's lines there are
the same in both): the pixels brighter than both the pixel above and the
one below by more than SPIKE. With the default they are at most MOST of
the pixels looked at (0.04 to 0.2%), and at most half of mipmapping=off's
(0.7 to 0.9%) in every frame.

    tests/far_picture.py WORK
"""

import glob
import os
import struct
import sys

SPIKE = 75          # summed over red, green and blue
MOST = 0.007
BOX = (520, 620, 760, 940)   # of 1280x960
FIRST = 7           # the frame at 3.5 seconds
BACKGROUND = (0x16, 0x27, 0x28)  # mission 16's, red, green and blue
FILLED = 0.15       # 0.23 to 0.43 (under 0.01 without the fill)


def spikes(path):
    with open(path, "rb") as f:
        d = f.read()
    off = struct.unpack_from("<I", d, 10)[0]
    w, h = struct.unpack_from("<ii", d, 18)
    flip = h > 0
    h = abs(h)
    if (w, h) != (1280, 960):
        return None
    x0, y0, x1, y1 = BOX
    count = total = 0
    for x in range(x0, x1):
        col = []
        for y in range(y0, y1):
            o = off + ((h - 1 - y) if flip else y) * w * 4 + x * 4
            col.append(d[o] + d[o + 1] + d[o + 2])
        for i in range(1, len(col) - 1):
            total += 1
            if col[i] - max(col[i - 1], col[i + 1]) > SPIKE:
                count += 1
    return count / total


def filled(path):
    """The share of BOX's pixels of the background's colour, within 6 of
    each of its parts."""
    with open(path, "rb") as f:
        d = f.read()
    off = struct.unpack_from("<I", d, 10)[0]
    w, h = struct.unpack_from("<ii", d, 18)
    flip = h > 0
    h = abs(h)
    x0, y0, x1, y1 = BOX
    count = total = 0
    for y in range(y0, y1):
        row = off + ((h - 1 - y) if flip else y) * w * 4
        for x in range(x0, x1):
            o = row + x * 4
            total += 1
            if (abs(d[o + 2] - BACKGROUND[0]) <= 6 and abs(d[o + 1] - BACKGROUND[1]) <= 6
                    and abs(d[o] - BACKGROUND[2]) <= 6):
                count += 1
    return count / total


def main(argv):
    work = argv[-1]
    a = sorted(glob.glob(os.path.join(work, "shots", "*.bmp")))[FIRST:]
    b = sorted(glob.glob(os.path.join(work, "baseline-shots", "*.bmp")))[FIRST:]
    failures = []
    if len(a) < 6 or [os.path.basename(p) for p in a] != [os.path.basename(p) for p in b]:
        failures.append(f"{len(a)} frames with mipmapping=off, {len(b)} with the default, not the same ones")
        a = b = []
    nearest, averaged, fills = [], [], []
    for pa, pb in zip(a, b):
        sa, sb = spikes(pa), spikes(pb)
        if sa is None or sb is None:
            failures.append(f"{os.path.basename(pa)}: not 1280x960")
            continue
        nearest.append(sa)
        averaged.append(sb)
        for p in (pa, pb):
            fa = filled(p)
            fills.append(fa)
            if fa < FILLED:
                failures.append(f"{os.path.relpath(p, work)}: {fa:.1%} of the river's pixels are the background's "
                                f"colour, fewer than {FILLED:.0%}")
        if sb > MOST:
            failures.append(f"{os.path.basename(pa)}: {sb:.2%} of the pixels are bright lines, more than {MOST:.2%}")
        if sb * 2 > sa:
            failures.append(f"{os.path.basename(pa)}: {sb:.2%} of the pixels are bright lines, "
                            f"more than half of mipmapping=off's {sa:.2%}")
    if nearest:
        print(f"far-picture: {len(nearest)} frames each way; pixels brighter than those above and below: "
              f"{min(averaged):.2%} to {max(averaged):.2%} with the default, "
              f"{min(nearest):.2%} to {max(nearest):.2%} with mipmapping=off; "
              f"the background's colour {min(fills):.1%} to {max(fills):.1%}")
    with open(os.path.join(work, "baseline.txt"), errors="replace") as f:
        text = f.read()
    import re
    m = re.search(r"(\d+) far faces of the ground with the whole picture", text)
    if not m or int(m.group(1)) < 1000:
        failures.append("the default's far faces were not drawn with their whole picture")
    for f in failures:
        print("far-picture: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

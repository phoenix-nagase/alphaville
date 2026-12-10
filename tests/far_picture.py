#!/usr/bin/env python3
"""Checks that a far texture is averaged, not the nearest texel (far=smooth,
the default; docs/settings.md): the far-picture test, tests/CMakeLists.txt.
Mission 16's flight, level along its canyon over the river, in a 1280x960
window, a frame every half second, twice: with far=console (WORK/shots)
and with the default (WORK/baseline-shots).

The river's texture is a few bright texels among undrawn ones. Seen along
its plane a pixel covers tens of them down and less than one across: the
nearest texel is a bright line a pixel high wherever a row of pixels
happens on a bright texel, other rows each frame. Averaged, a pixel is the
share of bright texels it covers, and the lines are gone.

Counted in the frames from 3.5 seconds on, in the picture's middle below
the horizon (the river and the canyon's foot; the HUD's lines there are
the same in both): the pixels brighter than both the pixel above and the
one below by more than SPIKE. With the default they are at most MOST of
the pixels looked at (0.3 to 0.45%), and at most half of far=console's
(1.1 to 1.6%) in every frame.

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


def main(argv):
    work = argv[-1]
    a = sorted(glob.glob(os.path.join(work, "shots", "*.bmp")))[FIRST:]
    b = sorted(glob.glob(os.path.join(work, "baseline-shots", "*.bmp")))[FIRST:]
    failures = []
    if len(a) < 6 or [os.path.basename(p) for p in a] != [os.path.basename(p) for p in b]:
        failures.append(f"{len(a)} frames with far=console, {len(b)} with the default, not the same ones")
        a = b = []
    nearest, averaged = [], []
    for pa, pb in zip(a, b):
        sa, sb = spikes(pa), spikes(pb)
        if sa is None or sb is None:
            failures.append(f"{os.path.basename(pa)}: not 1280x960")
            continue
        nearest.append(sa)
        averaged.append(sb)
        if sb > MOST:
            failures.append(f"{os.path.basename(pa)}: {sb:.2%} of the pixels are bright lines, more than {MOST:.2%}")
        if sb * 2 > sa:
            failures.append(f"{os.path.basename(pa)}: {sb:.2%} of the pixels are bright lines, "
                            f"more than half of far=console's {sa:.2%}")
    if nearest:
        print(f"far-picture: {len(nearest)} frames each way; pixels brighter than those above and below: "
              f"{min(averaged):.2%} to {max(averaged):.2%} with the default, "
              f"{min(nearest):.2%} to {max(nearest):.2%} with far=console")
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

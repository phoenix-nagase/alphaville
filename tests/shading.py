#!/usr/bin/env python3
"""Checks the shading per pixel (pixellighting=on, the default;
docs/settings.md, docs/native-3d.md): the shading test,
tests/CMakeLists.txt. Mission 1's flight flown by tests/scripts/look.txt
(behind the aircraft, the view turned about it) in a 1280x960 window, a
frame every half second, twice: with the default (WORK/shots,
WORK/output.txt) and with pixellighting=off (WORK/baseline-shots,
WORK/baseline.txt).

By what the development build says when it quits:

  - with the default the aircraft's lit model is given its normals, and at
    every corner the light's formula in floating point, which a pixel at
    the corner is drawn with, is within a shade (1 of 255) of the colour
    the coprocessor works out for that corner, the game's; and the
    ground's cells are given to fade by the pixel;
  - with pixellighting=off neither: no corner, no cell.

By the pictures: the two differ in a part of every frame that has the
ground's far edge or the aircraft in it, and in a small part: the shading
fills in between the corners and the faces, and leaves the rest of the
picture as it is.

That a pixel at a corner is the corner's colour and one between is the
light on the normal between, and that a pixel in the fog is the colour its
depth gives, are checked on PsyCross's own drawing (tests/mesh.c, the
mesh-gpu test).

    tests/shading.py WORK
"""

import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from models_picture import load  # noqa: E402

LINE = re.compile(r"shading per pixel: (\d+) corners of the lit model, a corner's colour ([\d.]+) at most "
                  r"from the coprocessor's; (\d+) cells and map objects in the fog by the pixel")
FRAMES = 40
LEAST, MOST = 0.002, 0.25   # the share of the median frame's pixels that differ
OFF = 1.0                   # a corner's colour from the coprocessor's, at most


def said(path):
    with open(path, errors="replace") as f:
        m = LINE.search(f.read())
    return (int(m.group(1)), float(m.group(2)), int(m.group(3))) if m else None


def main(argv):
    work = argv[-1]
    failures = []
    pixel = said(os.path.join(work, "output.txt"))
    console = said(os.path.join(work, "baseline.txt"))
    if not pixel or not console:
        failures.append("the game did not say what it shaded per pixel")
    else:
        print(f"shading: {pixel[0]} corners of the lit model lit per pixel, a corner's colour {pixel[1]:.2f} "
              f"at most from the coprocessor's; {pixel[2]} cells and map objects in the fog by the pixel; "
              f"with pixellighting=off {console[0]} and {console[2]}")
        if pixel[0] < 10000:
            failures.append(f"{pixel[0]} corners lit per pixel, fewer than 10000")
        if pixel[1] > OFF:
            failures.append(f"a corner's colour is {pixel[1]:.2f} from the coprocessor's, more than {OFF}")
        if pixel[2] < 10000:
            failures.append(f"{pixel[2]} cells in the fog by the pixel, fewer than 10000")
        if console[0] or console[2]:
            failures.append(f"with pixellighting=off {console[0]} corners and {console[2]} cells are shaded per pixel")

    a = sorted(glob.glob(os.path.join(work, "shots", "*.bmp")))
    b = sorted(glob.glob(os.path.join(work, "baseline-shots", "*.bmp")))
    if len(a) < FRAMES or [os.path.basename(p) for p in a] != [os.path.basename(p) for p in b]:
        failures.append(f"{len(a)} frames with the default, {len(b)} with pixellighting=off, not the same ones")
        a = b = []
    shares = []
    deepest = 0
    # every fourth frame, every third pixel
    for pa, pb in list(zip(a, b))[::4]:
        da, w, h = load(pa)
        db, wb, hb = load(pb)
        if (w, h) != (wb, hb):
            failures.append(f"{os.path.basename(pa)}: {w}x{h} and {wb}x{hb}")
            continue
        n = differ = 0
        for i in range(0, len(da), 12):
            d = abs(da[i] - db[i]) + abs(da[i + 1] - db[i + 1]) + abs(da[i + 2] - db[i + 2])
            n += 1
            if d:
                differ += 1
                if deepest < d:
                    deepest = d
        shares.append(differ / n)
    shares.sort()
    if shares:
        median = shares[len(shares) // 2]
        print(f"shading: {len(shares)} frames each way; {median:.3%} of the median frame's pixels differ, "
              f"{shares[0]:.3%} to {shares[-1]:.3%}; a pixel by {deepest} at most")
        if median < LEAST or median > MOST:
            failures.append(f"{median:.3%} of the median frame's pixels differ, not {LEAST:.1%} to {MOST:.0%}")
    for f in failures:
        print("shading: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

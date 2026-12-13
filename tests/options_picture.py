#!/usr/bin/env python3
"""Checks the picture's settings of 0.5 (docs/settings.md): the
picture-default, picture-filtering, picture-edges, picture-dither,
picture-far, picture-depth, picture-lines, picture-sprites and
picture-sprites-between tests, tests/CMakeLists.txt. Mission 1's flight flown by
tests/scripts/turn.txt in a 1280x960 window (picture-sprites-between:
1440x1080), a frame every half second,
twice: with the settings' lines given (WORK/shots) and with none
(WORK/baseline-shots):

  default: filtering=console, edges=smooth and dither=console written
    out: every frame the same pixels as with no setting, which is what
    the game drew before there were any (but for a GPU's own few pixels
    apart: SAME_SHARE, SAME_DEPTH);
  filtering: filtering=smooth: the frames differ in a share of their
    pixels, the ground's and the aircraft's textures, and not in most;
  edges: edges=console, one sample a pixel where the default has four:
    they differ along the polygons' edges, in a small share of the pixels;
  dither: dither=off: they differ wherever a polygon is shaded, each
    pixel by no more than a few layers of the pattern (4 of 255 a colour each).
  lines: lines=console, the HUD's lines a console's pixel wide where the
    default draws them thin: they differ along the HUD's lines, in a small
    share of the pixels.
  sprites: sprites=console, the 2D's textures the nearest texel where the
    default draws them sharp: at four times the console's resolution
    every frame the same pixels (as default);
  sprites-between: the same at four and a half times: they differ at the
    pixels between two texels of the HUD's text and pictures, a small
    share.

That the filter takes no texel from outside a polygon's own part of the
texture and leaves every other polygon alone, and what the samples and the
pattern do to one polygon, are checked on PsyCross's own drawing
(tests/mesh.c, the mesh-gpu test); here, that the game runs with each and
its picture changes as much as it should.

    tests/options_picture.py default|filtering|edges|dither|far|depth|lines|sprites|sprites-between WORK
"""

import glob
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from models_picture import load  # noqa: E402

FRAMES = 8
# the share of a frame's pixels that differ, at least and at most, in the
# median frame; and the most a pixel's colour may differ by, summed over
# red, green and blue (None: any)
RULES = {
    "default": (0.0, 0.0, None),
    "filtering": (0.02, 0.9, None),
    "edges": (0.0005, 0.15, None),
    "dither": (0.05, 1.0, 40),
    "far": (0.02, 0.5, None),
    "depth": (0.00001, 0.01, None),
    "lines": (0.0005, 0.05, None),
    "sprites": (0.0, 0.0, None),
    "sprites-between": (0.002, 0.1, None),
}


# the most two drawings of the same picture differ by (above): a frame's
# share of its pixels, and a pixel's colours summed
SAME_SHARE = 0.0001
SAME_DEPTH = 4


def main(argv):
    mode, work = argv[1], argv[-1]
    least, most, depth = RULES[mode]
    a = sorted(glob.glob(os.path.join(work, "shots", "*.bmp")))
    b = sorted(glob.glob(os.path.join(work, "baseline-shots", "*.bmp")))
    failures = []
    if len(a) < FRAMES or [os.path.basename(p) for p in a] != [os.path.basename(p) for p in b]:
        failures.append(f"{len(a)} frames with the settings, {len(b)} without, not the same ones")
        a = b = []
    shares = []
    deepest = 0
    for pa, pb in zip(a, b):
        da, w, h = load(pa)
        db, wb, hb = load(pb)
        if (w, h) != (wb, hb):
            failures.append(f"{os.path.basename(pa)}: {w}x{h} and {wb}x{hb}")
            continue
        if da == db:
            shares.append(0.0)
            continue
        n = differ = 0
        # every third pixel
        for i in range(0, len(da), 12):
            d = abs(da[i] - db[i]) + abs(da[i + 1] - db[i + 1]) + abs(da[i + 2] - db[i + 2])
            n += 1
            if d:
                differ += 1
                if deepest < d:
                    deepest = d
        # (a frame that differs only in pixels not looked at still differs)
        shares.append(max(differ, 1) / n)
    shares.sort()
    if shares:
        median = shares[len(shares) // 2]
        print(f"options-picture: {mode}: {len(shares)} frames each way; {median:.3%} of the median frame's "
              f"pixels differ, {shares[0]:.3%} to {shares[-1]:.3%}; a pixel by {deepest} at most")
        if median < least or median > most:
            failures.append(f"{median:.3%} of the median frame's pixels differ, not {least:.2%} to {most:.2%}")
        # the same pixels, but for a GPU's own few: NVIDIA's GL on Windows drew
        # one frame of 17 a few pixels apart, by 3 of 255 at most, twice the
        # same flight with the same picture (SAME_SHARE, SAME_DEPTH); a setting
        # that changed the picture changes far more
        if mode in ("default", "sprites") and (shares[-1] > SAME_SHARE or deepest > SAME_DEPTH):
            failures.append(f"a frame differs in {shares[-1]:.3%} of its pixels, a pixel by {deepest}")
        if depth is not None and deepest > depth:
            failures.append(f"a pixel differs by {deepest}, more than {depth}")
    for f in failures:
        print("options-picture: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

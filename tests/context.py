#!/usr/bin/env python3
"""Checks the GL context lost and made again (PsyX_LoseContext, a script's
"context lose" lines; docs/android.md, "The lifecycle"): mission 1's flight
in a 640x480 window with text=vector and the touch controls shown, the
context lost at five and at six seconds (tests/scripts/context.txt), and
again without the losses (context-baseline.txt), a frame every half second
from four seconds on (--shots).

- PsyCross and the platform say each context made again, two of them;
- the game the same (--log state);
- the frames the same as the baseline's: those before the first loss, and
  the last two, byte for byte; those between, but for a few pixels at
  most (FEW: the far ground's copies, which are made again over the
  frames after a loss; one pixel was seen).

    tests/context.py WORK
"""

import glob
import os
import re
import struct
import sys

FEW = 30  # pixels of 640x480


def pixels(path):
    data = open(path, "rb").read()
    offset = struct.unpack_from("<I", data, 10)[0]
    width, height = struct.unpack_from("<ii", data, 18)
    bpp = struct.unpack_from("<H", data, 28)[0]
    return data[offset:], width, abs(height), bpp // 8


def differ(a, b):
    pa, w, h, n = pixels(a)
    pb, wb, hb, nb = pixels(b)
    if (w, h, n) != (wb, hb, nb):
        return w * h
    row = (w * n + 3) & ~3
    count = 0
    for y in range(h):
        ra = pa[y * row:y * row + w * n]
        rb = pb[y * row:y * row + w * n]
        if ra != rb:
            count += sum(ra[x * n:x * n + 3] != rb[x * n:x * n + 3] for x in range(w))
    return count


def main():
    work = sys.argv[1]
    out = open(os.path.join(work, "output.txt")).read()
    base = open(os.path.join(work, "baseline.txt")).read()
    failures = []

    made = re.findall(r"alphaville: the GL context made again \((\d+)\)", out)
    print("contexts made again:", made)
    if made != ["1", "2"] or out.count("the GL context was made again") != 2:
        failures.append("not two contexts made again, by PsyCross and the platform")
    if "context made again" in base:
        failures.append("the baseline made a context again")

    states = re.findall(r"state: frame \d+: [0-9a-f]+", out)
    if not states or states != re.findall(r"state: frame \d+: [0-9a-f]+", base):
        failures.append(f"the game's state differs from the baseline's ({len(states)} digests)")

    shots = sorted(glob.glob(os.path.join(work, "shots", "*.bmp")))
    names = [os.path.basename(s) for s in shots]
    if len(shots) < 6 or names != sorted(os.path.basename(s) for s in glob.glob(os.path.join(work, "baseline-shots", "*.bmp"))):
        failures.append(f"not the same frames taken in both runs ({len(shots)})")
    for i, shot in enumerate(shots):
        ms = int(os.path.basename(shot).split("-")[1].split(".")[0])
        n = differ(shot, os.path.join(work, "baseline-shots", os.path.basename(shot)))
        print(f"{ms / 1000:.1f} s: {n} pixels differ from the baseline's")
        exact = ms <= 5000 or i >= len(shots) - 2
        if (exact and n) or n > FEW:
            failures.append(f"the frame at {ms / 1000:.1f} s differs from the baseline's in {n} pixels")

    for f in failures:
        print("FAILED:", f)
    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

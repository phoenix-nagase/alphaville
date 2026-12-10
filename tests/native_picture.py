#!/usr/bin/env python3
"""Checks that the ground drawn as meshes (vertices=native, the default;
docs/native-3d.md) makes the picture the game's polygons make: the
ground-picture test, tests/CMakeLists.txt. One flight, by
tests/scripts/high.txt, drawn twice in a 1280x960 window, with
vertices=precise (WORK/shots, a frame every half second) and with the
default (WORK/baseline-shots):

  - while the aircraft climbs from its height, the ground far below and
    out to the fog, the two pictures are nearly the same: the same faces
    at the same places with the same textures, in the same order, over the
    sky and under the buildings and the HUD. At most FAR_LIMIT of the
    pixels differ by more than a shade. (A mesh that does not cover what
    was drawn before it, or a row of far cells left out, is 3% and more.)
  - over the high ground, the nose down, and back near the ground, the
    pictures differ where the game's polygons do what the meshes do not:
    cut, with their textures moved, dropped at the camera, placed at whole
    units. At most NEAR_LIMIT differ: the ground is there, with its
    textures.

    tests/native_picture.py WORK
"""

import glob
import os
import struct
import sys

FAR_LIMIT = 0.005   # 0.0002 at most, before 12 seconds
NEAR_LIMIT = 0.15   # 0.08 at most, after
FAR_UNTIL = 12000   # the game's milliseconds
SHADE = 48          # the sum of the three colours' differences


def load(path):
    with open(path, "rb") as f:
        d = f.read()
    off = struct.unpack("<I", d[10:14])[0]
    w, h = struct.unpack("<ii", d[18:26])
    return d[off:off + w * abs(h) * 4], w, abs(h)


def main(argv):
    work = argv[1]
    a = sorted(glob.glob(os.path.join(work, "shots", "*.bmp")))
    b = sorted(glob.glob(os.path.join(work, "baseline-shots", "*.bmp")))
    failures = []
    if len(a) < 30 or [os.path.basename(p) for p in a] != [os.path.basename(p) for p in b]:
        failures.append(f"{len(a)} frames with vertices=precise, {len(b)} with the default, not the same ones")
        a = b = []
    worst = {"far": 0.0, "near": 0.0}
    for pa, pb in zip(a, b):
        da, w, h = load(pa)
        db, wb, hb = load(pb)
        # the frame's time, the game's milliseconds, is in its name
        at = int(os.path.basename(pa).split("-")[1].split(".")[0])
        if (w, h) != (wb, hb):
            failures.append(f"{os.path.basename(pa)}: {w}x{h} and {wb}x{hb}")
            continue
        n = far = 0
        # every seventh pixel
        for i in range(0, len(da), 28):
            n += 1
            far += abs(da[i] - db[i]) + abs(da[i + 1] - db[i + 1]) + abs(da[i + 2] - db[i + 2]) > SHADE
        share = far / n
        kind = "far" if at < FAR_UNTIL else "near"
        worst[kind] = max(worst[kind], share)
        limit = FAR_LIMIT if kind == "far" else NEAR_LIMIT
        if share > limit:
            failures.append(f"{os.path.basename(pa)}: {share:.2%} of the pixels differ by more than a shade, "
                            f"more than {limit:.1%}")
    print(f"ground-picture: {len(a)} frames each way; before {FAR_UNTIL / 1000:.0f} seconds {worst['far']:.3%} "
          f"of a frame's pixels differ by more than a shade at most, after {worst['near']:.2%}")
    for f in failures:
        print("ground-picture: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

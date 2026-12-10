#!/usr/bin/env python3
"""Checks that the models drawn as meshes (vertices=native, the default;
docs/native-3d.md) make the picture the game's polygons make: the
models-picture tests, tests/CMakeLists.txt. One flight of mission 1 drawn
twice in a 1280x960 window, with --models-polygons (WORK/shots, a frame
every half second: the models the game's polygons, projected by the
geometry coprocessor and found again by PsyCross, as with
vertices=precise, over the ground as meshes) and without (WORK/baseline-
shots: the models meshes too):

  look: flown by tests/scripts/look.txt, from the cockpit, then from
    behind the aircraft (the model lit by the sun, its parts), the view
    turned there (its faces drawn from the back too);
  replay: the flight won after five seconds and its replay, whose camera
    looks at the aircraft from close by, all round (the model the other
    aircraft are drawn from).

In every frame at most LIMIT of the pixels differ by more than a shade: the
same faces at the same places, with the same textures and colours, in the
same order (an aircraft not drawn, or drawn without its light, is 2% of
the picture and more from behind it). What does differ is the faces seen
nearly edge-on, which the game leaves out when their corners' whole pixels
fall in a line, and, while the look turns the view behind the aircraft
(the script's times, TURNED), the aircraft's edges: the turn is rounded to
quarter units by the coprocessor's path, which puts the aircraft up to a
pixel and a third from where the mesh is; TURNED_LIMIT there. And the
models were given as meshes, every face.

    tests/models_picture.py [look|replay] WORK
"""

import glob
import os
import re
import struct
import sys

LIMIT = {"look": 0.0005, "replay": 0.003}  # 0.00014 and 0.00095 at most
TURNED = ((18000, 21400), (22000, 26400))  # the game's milliseconds, in look.txt's flight
TURNED_LIMIT = 0.015                       # 0.0078
FRAMES = {"look": 30, "replay": 60}       # at least so many compared
SHADE = 48                                # the sum of the three colours' differences


def load(path):
    with open(path, "rb") as f:
        d = f.read()
    off = struct.unpack("<I", d[10:14])[0]
    w, h = struct.unpack("<ii", d[18:26])
    return d[off:off + w * abs(h) * 4], w, abs(h)


def main(argv):
    mode = argv[1] if len(argv) > 2 else "look"
    work = argv[-1]
    a = sorted(glob.glob(os.path.join(work, "shots", "*.bmp")))
    b = sorted(glob.glob(os.path.join(work, "baseline-shots", "*.bmp")))
    failures = []
    if len(a) < FRAMES[mode] or [os.path.basename(p) for p in a] != [os.path.basename(p) for p in b]:
        failures.append(f"{len(a)} frames with --models-polygons, {len(b)} without, not the same ones")
        a = b = []
    worst, where, worst_turned = 0.0, "", 0.0
    for pa, pb in zip(a, b):
        da, w, h = load(pa)
        db, wb, hb = load(pb)
        if (w, h) != (wb, hb):
            failures.append(f"{os.path.basename(pa)}: {w}x{h} and {wb}x{hb}")
            continue
        n = far = 0
        # every third pixel
        for i in range(0, len(da), 12):
            n += 1
            far += abs(da[i] - db[i]) + abs(da[i + 1] - db[i + 1]) + abs(da[i + 2] - db[i + 2]) > SHADE
        share = far / n
        # the frame's time, the game's milliseconds, is in its name
        at = int(os.path.basename(pa).split("-")[1].split(".")[0])
        limit = LIMIT[mode]
        if mode == "look" and any(start <= at < end for start, end in TURNED):
            limit = TURNED_LIMIT
            worst_turned = max(worst_turned, share)
        elif share > worst:
            worst, where = share, os.path.basename(pa)
        if share > limit:
            failures.append(f"{os.path.basename(pa)}: {share:.2%} of the pixels differ by more than a shade, "
                            f"more than {limit:.2%}")
    print(f"models-picture: {mode}: {len(a)} frames each way; {worst:.3%} of a frame's pixels differ by more "
          f"than a shade at most ({where})" + (f", {worst_turned:.3%} with the view turned" if mode == "look" else ""))
    with open(os.path.join(work, "baseline.txt"), errors="replace") as f:
        m = re.search(r"(\d+) faces of the models given as meshes, (\d+) without a packet", f.read())
    if not m or int(m.group(1)) < 10000 or int(m.group(2)):
        failures.append("the models were not given as meshes, every face: " + (m.group(0) if m else "no count"))
    for f in failures:
        print("models-picture: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

#!/usr/bin/env python3
"""Checks that the effects drawn as meshes (vertices=native, the default;
docs/native-3d.md) make the picture the game's packets make: the
effects-picture tests, tests/CMakeLists.txt. One flight drawn twice in a
1280x960 window, with --effects-polygons (WORK/shots, a frame every half
second: the effects the game's lines, tiles and polygons, projected by the
geometry coprocessor, over the ground and the models as meshes) and
without (WORK/baseline-shots: the effects meshes too):

  combat: mission 1 flown by tests/scripts/combat.txt, the gun held and a
    missile every second and a half: the rounds and the smoke;
  rain: mission 23, the same way, in its rain;
  debris: mission 28, the same way: its first targets blow up in pieces;
  stars: mission 16 flown by tests/scripts/turn.txt, under its stars;
  look: mission 1 flown by tests/scripts/look.txt, from behind the
    aircraft: its exhausts, the view turned too.

In three frames of four at most LIMIT of the pixels differ by more than a
shade, and in none more than NEAR. The frames that differ more are those
with a missile's smoke around the camera, just after it is fired: the
coprocessor cannot place a puff a few units from the camera (its pixels
end at 1023 either way, so the puff is drawn whole, squeezed into them,
where it should fill the view many times over); the mesh is as large as
it is. And the kinds of the flight were given as meshes, each with a
packet.

    tests/effects_picture.py [combat|rain|debris|stars|look] WORK
"""

import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from models_picture import SHADE, load  # noqa: E402

LIMIT = 0.003  # 0.0015 at most, but the frames with smoke around the camera
NEAR = 0.35    # 0.27 at most
FRAMES = 20    # at least so many compared
# the kinds a flight must have given as meshes, at least so many
KINDS = {
    "combat": {"rounds": 1000, "sprites": 1000},
    "rain": {"rounds": 500, "of the rain": 10000},
    "debris": {"rounds": 500, "sprites": 500, "debris": 100},
    "stars": {"stars": 10000},
    "look": {"sprites": 100, "exhausts' triangles": 500},
}
COUNTS = re.compile(r"effects given as meshes: (.*); (\d+) without a packet")


def main(argv):
    mode = argv[1] if len(argv) > 2 else "combat"
    work = argv[-1]
    a = sorted(glob.glob(os.path.join(work, "shots", "*.bmp")))
    b = sorted(glob.glob(os.path.join(work, "baseline-shots", "*.bmp")))
    failures = []
    if len(a) < FRAMES or [os.path.basename(p) for p in a] != [os.path.basename(p) for p in b]:
        failures.append(f"{len(a)} frames with --effects-polygons, {len(b)} without, not the same ones")
        a = b = []
    shares = []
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
        shares.append((far / n, os.path.basename(pa)))
    shares.sort()
    if shares:
        most = shares[len(shares) * 3 // 4 - 1]
        print(f"effects-picture: {mode}: {len(shares)} frames each way; in three of four {most[0]:.3%} of the "
              f"pixels or fewer differ by more than a shade, {shares[-1][0]:.2%} at most ({shares[-1][1]})")
        if most[0] > LIMIT:
            failures.append(f"a quarter of the frames differ in more than {most[0]:.2%} of their pixels, over {LIMIT:.2%}")
        if shares[-1][0] > NEAR:
            failures.append(f"{shares[-1][1]}: {shares[-1][0]:.2%} of the pixels differ, more than {NEAR:.0%}")
    with open(os.path.join(work, "baseline.txt"), errors="replace") as f:
        m = COUNTS.search(f.read())
    if not m:
        failures.append("no count of the effects given as meshes")
    else:
        counts = {name: int(n) for n, name in re.findall(r"(\d+) ([^,;]+)", m.group(1))}
        for kind, least in KINDS[mode].items():
            if counts.get(kind, 0) < least:
                failures.append(f"{counts.get(kind, 0)} {kind} given as meshes, fewer than {least}")
        if int(m.group(2)):
            failures.append(f"{m.group(2)} meshes without a packet")
    with open(os.path.join(work, "output.txt"), errors="replace") as f:
        m = COUNTS.search(f.read())
    if not m or any(int(n) for n in re.findall(r"(\d+) ", m.group(1))):
        failures.append("--effects-polygons gave effects as meshes: " + (m.group(0) if m else "no count"))
    for f in failures:
        print("effects-picture: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

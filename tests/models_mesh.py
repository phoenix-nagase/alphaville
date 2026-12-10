#!/usr/bin/env python3
"""Checks that the models drawn as meshes (vertices=native, the default;
docs/native-3d.md) are the game's polygons: the models-mesh test,
tests/CMakeLists.txt. One flight drawn twice, by tests/scripts/look.txt,
which looks about from the cockpit and from behind the aircraft, the view
turned there (the port then draws the aircraft's faces from the back
too): with vertices=precise, the models' faces the console's polygons,
projected by the geometry coprocessor and found again by PsyCross
(WORK/precise.txt, the motion trace of 300 frames), and with the default,
each face a mesh (WORK/mesh.txt, the same frames). Of the polygons of the
player's aircraft seen from behind (the trace's group "player") and of
the other models (the missiles and the other aircraft, "objects"), those
within RANGE pixels of the screen's middle, past which the coprocessor's
pixels saturate:

  - the meshes were drawn, every one (the game's output counts them);
  - a polygon the game draws is a mesh, with its code, texture page,
    palette and places in the texture, within NEAR pixels: all but STRAY
    of them (a face nearly edge-on faces the camera by its corners'
    whole pixels and not by their places);
  - a mesh the game does not draw is such a face: the game leaves out a
    face whose corners' whole pixels are in a line, as most of a far
    model's are, and a mesh has it. None covers more than SLIVER square
    pixels;
  - the polygons drawn both ways are in the same order, but for ORDER of
    them (a face the game draws from the back and a mesh from the front,
    or the reverse);
  - a mesh's corner is where the coprocessor projected the same vertex
    (the trace is written to the hundredth of a pixel): within SAME for
    the models placed in the world, which have the port's translation
    both ways; for the aircraft seen from behind, within SAME for half of
    them and more, and within TURNED for the rest: the look's turn is
    rounded to whole quarter units by the coprocessor's path, and so is
    the place of a part that moves with the controls.

    tests/models_mesh.py WORK
"""

import collections
import os
import re
import sys

RANGE = 800    # pixels from the screen's middle
SAME = 0.03    # pixels; 0.01: the trace's hundredth, each way
TURNED = 1.5   # 1.30
NEAR = 3.0     # a whole pixel, and the coprocessor's rounding near the camera
STRAY = 0.04   # of the game's polygons; 0.007 and 0.018
SLIVER = 64.0  # square pixels; 28 and 41
ORDER = 0.04   # of the polygons drawn both ways; 0.019
GROUPS = {"4": "objects", "5": "player"}


def scenes(path):
    """{scene's note: [(group, key, corners)]} for the models' polygons, in
    the order drawn: key is the code, the texture page, the palette and the
    corners' places in the texture, corners [(x, y, id)]."""
    out, current = {}, None
    with open(path) as f:
        for line in f:
            if line.startswith("S "):
                current = out.setdefault(line.split(None, 2)[2].strip(), [])
            elif line.startswith("P ") and current is not None:
                w = line.split()
                n = int(w[5])
                corners = [(float(w[6 + 3 * i]), float(w[7 + 3 * i]), w[8 + 3 * i]) for i in range(n)]
                things = collections.Counter(c[2].rsplit(":", 1)[0] for c in corners)
                group, _, number = things.most_common(1)[0][0].partition(":")
                # not the group's things without a number (the effects)
                if group not in GROUPS or number == "ffffffff":
                    continue
                if any(abs(x - 160) > RANGE or abs(y - 120) > RANGE for x, y, _ in corners):
                    continue
                rest = w[6 + 3 * n:]
                texture = tuple(rest[:2]) + tuple((rest[2 + 3 * i], rest[3 + 3 * i]) for i in range(n)) if rest else ()
                current.append((group, (w[2], group) + texture, corners))
    return out


def area(corners):
    total = 0.0
    for i, (x0, y0, _) in enumerate(corners):
        x1, y1, _ = corners[(i + 1) % len(corners)]
        total += x0 * y1 - x1 * y0
    return abs(total) / 2


def main(argv):
    work = argv[1]
    failures = []
    with open(os.path.join(work, "baseline.txt"), errors="replace") as f:
        text = f.read()
    m = re.search(r"(\d+) faces of the models given as meshes, (\d+) without a packet", text)
    d = re.search(r"(\d+) meshes drawn, (\d+) polygons, (\d+) left out", text)
    if not m or not d:
        failures.append("the run does not count the models' meshes")
    elif int(m.group(1)) < 10000 or int(m.group(2)) or int(d.group(3)):
        failures.append(f"{m.group(1)} faces of the models as meshes, {m.group(2)} without a packet, "
                        f"{d.group(3)} not drawn")

    mesh = scenes(os.path.join(work, "mesh.txt"))
    base = scenes(os.path.join(work, "precise.txt"))
    if len(mesh) < 100 or set(mesh) != set(base):
        failures.append(f"{len(mesh)} frames traced with meshes, {len(base)} without, not the same ones")
    games = {g: 0 for g in GROUPS}       # the game's polygons
    stray = {g: 0 for g in GROUPS}       # of them, not a mesh
    more = {g: 0 for g in GROUPS}        # meshes the game does not draw
    sliver = {g: 0.0 for g in GROUPS}    # the largest of them
    same = {g: [] for g in GROUPS}       # the corners' distances, at the same vertex
    order = pairs_count = 0
    for label, a in mesh.items():
        b = base.get(label, [])
        theirs = collections.defaultdict(list)
        for i, p in enumerate(b):
            theirs[p[1]].append(i)
            games[p[0]] += 1
        pairs = []
        for group, key, corners in a:
            # of the game's with its texture, the nearest
            near = [(max(max(abs(ca[0] - cb[0]), abs(ca[1] - cb[1])) for ca, cb in zip(corners, b[i][2])), i)
                    for i in theirs[key]]
            near = [c for c in near if c[0] <= NEAR]
            if not near:
                more[group] += 1
                sliver[group] = max(sliver[group], area(corners))
                continue
            i = min(near)[1]
            theirs[key].remove(i)
            pairs.append(i)
            for (xa, ya, ia), (xb, yb, ib) in zip(corners, b[i][2]):
                if ia == ib:
                    same[group].append(max(abs(xa - xb), abs(ya - yb)))
        for left in theirs.values():
            for i in left:
                stray[b[i][0]] += 1
        pairs_count += len(pairs)
        order += sum(1 for x, y in zip(pairs, pairs[1:]) if y < x)
    for g, name in GROUPS.items():
        got = sorted(same[g])
        worst = got[-1] if got else 0.0
        middle = got[len(got) // 2] if got else 0.0
        print(f"models-mesh: {name}: {len(mesh)} frames traced, {games[g]} polygons of the game's, {stray[g]} not "
              f"a mesh; {more[g]} meshes more, of {sliver[g]:.1f} square pixels at most; {len(got)} corners at "
              f"the vertex the projected polygon's was drawn at, half within {middle:.3f} pixels of it, "
              f"all within {worst:.3f}")
        if games[g] < 1000:
            failures.append(f"{name}: {games[g]} polygons, too few")
        if stray[g] > STRAY * games[g]:
            failures.append(f"{name}: {stray[g]} of the game's {games[g]} polygons not a mesh")
        if sliver[g] > SLIVER:
            failures.append(f"{name}: a mesh of {sliver[g]:.1f} square pixels the game does not draw")
        if middle > SAME or worst > (TURNED if name == "player" else SAME):
            failures.append(f"{name}: a mesh's corner {worst:.3f} pixels from where the vertex was projected, "
                            f"half of them {middle:.3f} or more")
    print(f"models-mesh: {order} of the {pairs_count} polygons drawn both ways before the one they follow")
    if order > ORDER * pairs_count:
        failures.append(f"{order} of {pairs_count} polygons in another order")
    for f in failures:
        print("models-mesh: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

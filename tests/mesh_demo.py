#!/usr/bin/env python3
"""Checks PsyCross's meshes in the game (docs/architecture.md, "Meshes"):
one flight drawn twice, by tests/scripts/look.txt, with the view turned
behind the aircraft, where the port draws the aircraft's faces from the
back too. In the run with --mesh-demo those are given to PsyCross as
meshes, their corners in the camera's space; in the baseline, as the
console's polygons, projected by the geometry coprocessor. Both runs write
the motion trace of the same frames (WORK/mesh.txt, WORK/baseline-mesh.txt):

  - the meshes were drawn, every one (the game's output counts them);
  - both traces have the same polygons in the same order, frame by frame:
    a mesh is drawn at its packet's place in the ordering table;
  - a mesh's corner is where the coprocessor projected the same vertex
    (the trace is written to the hundredth of a pixel), or, where the
    baseline drew the corner at its whole pixel or at another vertex's
    place, within NEAR pixels of it.

tests/CMakeLists.txt.

    tests/mesh_demo.py WORK
"""

import os
import re
import sys

SAME = 0.011  # pixels: the trace's hundredth
NEAR = 3.0    # a whole pixel, and the coprocessor's rounding near the camera


def scenes(path):
    out, current = {}, None
    with open(path) as f:
        for line in f:
            if line.startswith("S "):
                current = out.setdefault(line.split(None, 2)[2].strip(), [])
            elif line.startswith("P ") and current is not None:
                current.append(line.split())
    return out


def main(argv):
    work = argv[1]
    failures = []
    with open(os.path.join(work, "output.txt"), errors="replace") as f:
        m = re.search(r"(\d+) meshes drawn, (\d+) polygons, (\d+) left out", f.read())
    if not m:
        failures.append("the run does not count its meshes")
    elif int(m.group(1)) < 1000 or int(m.group(3)):
        failures.append(f"{m.group(1)} meshes drawn, {m.group(3)} left out")

    mesh = scenes(os.path.join(work, "mesh.txt"))
    base = scenes(os.path.join(work, "baseline-mesh.txt"))
    if len(mesh) < 100 or set(mesh) != set(base):
        failures.append(f"{len(mesh)} frames traced with meshes, {len(base)} without, not the same ones")
    changed = same = rest = 0
    worst_same = worst_rest = 0.0
    order = 0
    for label, a in mesh.items():
        b = base.get(label, [])
        if len(a) != len(b):
            order += 1
            continue
        for x, y in zip(a, b):
            if x == y:
                continue
            if x[1:4] != y[1:4] or x[5] != y[5]:
                order += 1
                continue
            changed += 1
            for i in range(int(x[5])):
                xa, ya, ia = x[6 + 3 * i: 9 + 3 * i]
                xb, yb, ib = y[6 + 3 * i: 9 + 3 * i]
                d = max(abs(float(xa) - float(xb)), abs(float(ya) - float(yb)))
                if ia == ib:
                    same += 1
                    worst_same = max(worst_same, d)
                else:
                    rest += 1
                    worst_rest = max(worst_rest, d)
    print(f"mesh-demo: {m.group(1) if m else 0} meshes drawn; {len(mesh)} frames traced, {changed} polygons "
          f"written differently: {same} corners at the vertex the projected polygon's was drawn at, "
          f"{worst_same:.3f} pixels from it at most; {rest} where that one was at its whole pixel or at "
          f"another vertex's place, {worst_rest:.2f} at most")
    if order:
        failures.append(f"{order} frames or polygons not the same ones in the same order")
    if not same:
        failures.append("no mesh's corner to compare")
    if worst_same > SAME:
        failures.append(f"a mesh's corner {worst_same:.3f} pixels from where the vertex was projected")
    if worst_rest > NEAR:
        failures.append(f"a mesh's corner {worst_rest:.2f} pixels from the polygon's whole pixel")
    for f in failures:
        print("mesh-demo: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

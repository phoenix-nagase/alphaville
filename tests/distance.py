#!/usr/bin/env python3
"""Checks the draw distance (drawdistance=far, farther; docs/draw-distance.md).

A flight flown twice by one script, with the setting and without (the
baseline), both with --log state,settings. The setting only draws: the
game's state, by its digests, is the baseline's. With it, the flight's
frames have ground past the console's distance (cells, each one mesh, and
their faces), and over the flight the map's objects, the models and the
high ground's cells named on the command line; without it, none. No mesh is left out for want of a
packet in either.

    tests/distance.py [objects] [models] [high] WORK
"""

import os
import re
import statistics
import sys

FRAME = re.compile(r"settings: frame (\d+) at [\d.]+ s: .*?; meshes (\d+) .*? fogged (\d+) .*? "
                   r"past cells (\d+) faces (\d+) objects (\d+) models (\d+) effects (\d+);")
TOTAL = re.compile(r"past the console's distances: (\d+) cells of the ground \((\d+) the high ground's\), "
                   r"(\d+) faces, (\d+) map objects, (\d+) models, (\d+) effects; (\d+) cells within")

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def read(path):
    text = open(path).read()
    frames = [tuple(int(x) for x in m.groups()) for m in FRAME.finditer(text)]
    # the flight's frames: those with meshes
    flight = [f for f in frames if f[1] > 0]
    total = TOTAL.search(text)
    return {
        "text": text,
        "flight": flight,
        "total": tuple(int(x) for x in total.groups()) if total else None,
        "states": re.findall(r"state: frame \d+: \w+", text),
    }


def main():
    work = sys.argv[-1]
    want = sys.argv[1:-1]
    far = read(os.path.join(work, "output.txt"))
    base = read(os.path.join(work, "baseline.txt"))

    check(len(far["states"]) >= 8 and far["states"] == base["states"],
          f"the game's state the same as without the setting ({len(far['states'])} digests)")
    for name, run in (("with the setting", far), ("without", base)):
        check(len(run["flight"]) > 200 and run["total"] is not None,
              f"{name}: the flight's frames logged ({len(run['flight'])})")
        check(re.search(r"faces of the ground given as meshes, 0 without a packet", run["text"]) is not None
              and re.search(r"faces of the models given as meshes, 0 without a packet", run["text"]) is not None
              and re.search(r"meshes drawn, \d+ polygons, 0 left out", run["text"]) is not None,
              f"{name}: no mesh left out")
    if failures:
        sys.exit(1)

    cells = [f[3] for f in far["flight"]]
    faces = [f[4] for f in far["flight"]]
    with_cells = sum(c > 0 for c in cells)
    # (the flight up to the ceiling looks at the sky for seconds)
    check(with_cells >= (0.3 if "high" in want else 0.9) * len(cells),
          f"ground past the console's distance in {with_cells} of {len(cells)} frames "
          f"(a median of {statistics.median(cells):.0f} cells, {statistics.median(faces):.0f} faces)")
    check(all(f > 0 for c, f in zip(cells, faces) if c > 0) or statistics.median(faces) > 0,
          "those cells have faces")
    fogged = statistics.median(f[2] for f in far["flight"])
    fogged_base = statistics.median(f[2] for f in base["flight"])
    print(f"cells and map objects given a frame (pixellighting=on: in the fog by the pixel): "
          f"{fogged:.0f}, {fogged_base:.0f} without the setting")
    meshes = statistics.median(f[1] for f in far["flight"])
    meshes_base = statistics.median(f[1] for f in base["flight"])
    print(f"meshes a frame: {meshes:.0f}, {meshes_base:.0f} without the setting")
    total = far["total"]
    print(f"over the flight: {total[0]} cells ({total[1]} the high ground's), {total[2]} faces, {total[3]} map "
          f"objects, {total[4]} models, {total[5]} effects past the console's distances")
    if "objects" in want:
        check(total[3] > 0, f"map objects past the console's distance ({total[3]})")
    if "models" in want:
        check(total[4] > 0, f"aircraft and ground units past the console's distance ({total[4]})")
    if "high" in want:
        check(total[1] > 0, f"cells of the high ground's pattern past the console's distance ({total[1]})")
    check(all(f[3:] == (0, 0, 0, 0, 0) for f in base["flight"]) and base["total"][:6] == (0, 0, 0, 0, 0, 0),
          "nothing past the console's distances without the setting")

    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

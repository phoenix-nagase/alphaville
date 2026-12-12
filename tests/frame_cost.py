#!/usr/bin/env python3
"""What a frame costs the GL, counted (the frame-cost tests, tests/CMakeLists.txt).

A flight with framerate=display and logic=display on a display of 240 a
second (--logic-dt display:240), every frame drawn logged with its counts
(--log cost, PsyX_FrameCost): with distance=farther (WORK/output.txt) and
with the console's distance (WORK/baseline.txt). In every frame of each:

- no upload of VRAM's whole texture and no picture read back from the GPU:
  the game writes a palette now and then, which is uploaded alone, and never
  reads its frames (each made the CPU wait for the GPU, every frame);
- the GL's draw calls, state changes and uniforms within bounds some half
  again over what the flights draw (draw calls a few dozen to a hundred and
  some: the order table's runs of a texture format, blending and shade, not
  one a mesh), at most four tables (vertex uploads), and the vertices within
  the buffer's 65,536;
- with farther, the draw calls about as many as without (the far ground is
  in the same runs: at most 60 more at the median).

    tests/frame_cost.py WORK
"""

import os
import re
import sys

COST = re.compile(r"alphaville: cost: frame (\d+) (.*)")
# the most a frame, a half again over the most seen (mission 4's combat: 115
# draw calls, 95 changes of state, 1,100 uniforms, 3 tables, 31 thousand
# vertices with farther)
MOST = {"draws": 180, "states": 150, "uniforms": 1700, "tables": 4, "vertices": 65535,
        "uploads": 0, "readbacks": 0}
FRAMES = 1000


def frames(path):
    rows = []
    with open(path) as f:
        for line in f:
            m = COST.search(line)
            if m:
                words = m.group(2).split()
                rows.append({words[i]: int(words[i + 1]) for i in range(0, len(words) - 1, 2)})
    return rows


def median(values):
    values = sorted(values)
    return values[len(values) // 2] if values else 0


def main():
    work = sys.argv[1]
    ok = True
    medians = {}
    for name, file in (("farther", "output.txt"), ("console", "baseline.txt")):
        rows = frames(os.path.join(work, file))
        if len(rows) < FRAMES:
            print("frame-cost: %s: %d frames logged, fewer than %d" % (name, len(rows), FRAMES))
            ok = False
            continue
        for key, most in MOST.items():
            values = [r.get(key, 0) for r in rows]
            over = [i for i, v in enumerate(values) if v > most]
            print("frame-cost: %s: %s median %d, most %d (at most %d)%s" % (
                name, key, median(values), max(values), most,
                ", %d frames over, the first %d" % (len(over), over[0]) if over else ""))
            ok &= not over
        medians[name] = median([r["draws"] for r in rows])
    if len(medians) == 2:
        more = medians["farther"] - medians["console"]
        print("frame-cost: draw calls' median with farther %d, without %d" % (medians["farther"], medians["console"]))
        if more > 60:
            print("frame-cost: farther draws %d more a frame than the console's distance" % more)
            ok = False
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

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
  in the same runs: at most 60 more at the median);
- the far ground's averaged copies (PsyX_Mesh_FarCounts) made seldom: at
  most FAR_MEDIAN at the median, FAR_MOST in one frame (a texture newly in
  view, or its texels or palette written), and with farther the averaged
  polygons mostly drawn from them (FAR_SHARE), none left without one for
  want of a free copy.

    tests/frame_cost.py WORK
    tests/frame_cost.py horizon WORK

"horizon" is the frame-cost-horizon test: the draw distance's worst case
as a playtest flew it, mission 1's start level over the sea toward the
horizon in a wide window (2560x1080), with distance=farther and with the
console's distance, each frame timed (--frame-times, printed, no limit:
the times are the host's) and counted. Besides the bounds above, the
averaged polygons with farther drawn from the copies: before them each
pixel of the far ground looked up to 64 texels, which grows with the
distance and the window (docs/draw-distance.md); and the main thread's work
for a frame, its parts but the swap (the game's drawing to the draw calls,
--frame-times' "frame parts"), within CPU_PER_THOUSAND milliseconds for
each thousand vertices at the median, or a millisecond in all (the frame's
fixed work, with the console's few), with farther and without.
"""

import os
import re
import sys

COST = re.compile(r"alphaville: cost: frame (\d+) (.*)")
FAR = re.compile(r"averaged polygons from the far copies (\d+), larger (\d+), none free (\d+); copies made (\d+)")
TIMES = re.compile(r"frame times at (\d+x\d+), (\d+) frames: (.*)")
# the most a frame, a half again over the most seen (mission 4's combat: 115
# draw calls, 95 changes of state, 1,100 uniforms, 3 tables, 31 thousand
# vertices with farther)
MOST = {"draws": 180, "states": 150, "uniforms": 1700, "tables": 4, "vertices": 65535,
        "uploads": 0, "readbacks": 0, "farcopies": 1500}
FRAMES = 1000
# the most copies made in one frame (above: the first frame of a flight
# makes them all, some 800 with farther), the most at the median (the sea's
# palette changes at every step of the game's, and its copies are made
# again: 18 a step in mission 1), and the share of the averaged polygons drawn
# from them with farther (those whose rectangle in the texture is larger
# than a copy, 64 texels, are averaged texel by texel: 1 to 2 in 100)
FAR_MOST = MOST["farcopies"]
FAR_MEDIAN = 40
FAR_SHARE = 0.95
# the main thread's milliseconds a frame for each thousand vertices drawn, its
# parts but the swap, at the median: some 0.08 on an M1 with farther; the
# 0.6 release's frames on Windows took 1.0 a thousand in all (docs/native-3d.md)
CPU_PER_THOUSAND = 0.25
PARTS = re.compile(r"frame parts: (.*)")
PART = re.compile(r"(\w+) median ([\d.]+) 90% ([\d.]+) mean ([\d.]+)")


def frames(path):
    rows = []
    with open(path) as f:
        for line in f:
            m = COST.search(line)
            if m:
                words = m.group(2).split()
                rows.append({words[i]: int(words[i + 1]) for i in range(0, len(words) - 1, 2)})
    return rows


def far_counts(path):
    with open(path) as f:
        for line in f:
            m = FAR.search(line)
            if m:
                return [int(g) for g in m.groups()]
    return None


def frame_times(path):
    with open(path) as f:
        for line in f:
            m = TIMES.search(line)
            if m:
                return m.group(1), int(m.group(2)), m.group(3).strip()
    return None


def frame_parts(path):
    with open(path) as f:
        for line in f:
            m = PARTS.search(line)
            if m:
                return {p[0]: float(p[1]) for p in PART.findall(m.group(1))}
    return None


def median(values):
    values = sorted(values)
    return values[len(values) // 2] if values else 0


def main():
    horizon = sys.argv[1] == "horizon"
    work = sys.argv[-1]
    least = 400 if horizon else FRAMES
    ok = True
    medians = {}
    for name, file in (("farther", "output.txt"), ("console", "baseline.txt")):
        path = os.path.join(work, file)
        if horizon:
            t = frame_times(path)
            if not t or t[1] == 0:
                print("frame-cost: %s: no frames timed" % name)
                ok = False
            else:
                print("frame-cost: %s at %s, %d frames: %s" % (name, t[0], t[1], t[2]))
        far = far_counts(path)
        if not far:
            print("frame-cost: %s: no count of the far copies" % name)
            ok = False
        else:
            found, other, missed, made = far
            print("frame-cost: %s: averaged polygons from the far copies %d, larger %d, none free %d; "
                  "copies made %d" % (name, found, other, missed, made))
            ok &= missed == 0
            if name == "farther" and found < FAR_SHARE * (found + other + missed):
                print("frame-cost: farther: under %d%% of the averaged polygons from the far copies"
                      % (FAR_SHARE * 100))
                ok = False
        rows = frames(path)
        if len(rows) < least:
            print("frame-cost: %s: %d frames logged, fewer than %d" % (name, len(rows), least))
            ok = False
            continue
        for key, most in MOST.items():
            values = [r.get(key, 0) for r in rows]
            over = [i for i, v in enumerate(values) if v > most]
            print("frame-cost: %s: %s median %d, most %d (at most %d)%s" % (
                name, key, median(values), max(values), most,
                ", %d frames over, the first %d" % (len(over), over[0]) if over else ""))
            ok &= not over
            if key == "farcopies" and median(values) > FAR_MEDIAN:
                print("frame-cost: %s: over %d far copies made in most frames" % (name, FAR_MEDIAN))
                ok = False
        medians[name] = median([r["draws"] for r in rows])
        if horizon:
            parts = frame_parts(path)
            vertices = median([r["vertices"] for r in rows])
            if not parts or "upload" not in parts:
                print("frame-cost: %s: no frame parts" % name)
                ok = False
            elif vertices:
                busy = sum(v for k, v in parts.items() if k != "swap")
                print("frame-cost: %s: the main thread's parts but the swap %.2f ms at the median, %.3f a "
                      "thousand vertices of %d (at most %.2f)" % (name, busy, busy * 1000 / vertices, vertices,
                                                                 CPU_PER_THOUSAND))
                # a frame of few vertices has its fixed work: a millisecond lets it be
                if busy * 1000 / vertices > CPU_PER_THOUSAND and busy > 1.0:
                    ok = False
    if len(medians) == 2:
        more = medians["farther"] - medians["console"]
        print("frame-cost: draw calls' median with farther %d, without %d" % (medians["farther"], medians["console"]))
        if more > 60:
            print("frame-cost: farther draws %d more a frame than the console's distance" % more)
            ok = False
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

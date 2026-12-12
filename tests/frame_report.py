#!/usr/bin/env python3
"""Checks the frame report a player sends (--frame-report, docs/release.md):
the frame-report test, tests/CMakeLists.txt. Mission 1's flight with
distance=farther and --frame-report 1: at least two lines, each with the
window's size, every setting that changes a frame's cost at a value in
effect (none unknown, distance=farther), the frames and their rate, the
medians and 90th percentiles of the frame's, the CPU's and the GPU's times,
of the draw calls and of the vertices, and the far copies made.

    tests/frame_report.py WORK
"""

import os
import re
import sys

LINE = re.compile(
    r"alphaville: frame report: (\d+)x(\d+), (.*); (\d+) frames in ([\d.]+) s, ([\d.]+) a second, "
    r"(\d+) in the menus; frame median ([\d.]+) 90% ([\d.]+); cpu median ([\d.]+) 90% ([\d.]+); "
    r"gpu median ([\d.]+) 90% ([\d.]+); draws median (\d+) 90% (\d+); "
    r"vertices median (\d+) 90% (\d+); farcopies (\d+)$")
SETTINGS = ("distance", "far", "edges", "vertices", "filtering", "shading", "depth", "framerate",
            "logic", "widescreen")


def main():
    work = sys.argv[1]
    lines = []
    with open(os.path.join(work, "output.txt")) as f:
        for text in f:
            if "frame report:" in text:
                lines.append(text.rstrip("\n"))
    ok = len(lines) >= 2
    if not ok:
        print("frame-report: %d lines, fewer than 2" % len(lines))
    drawn = 0
    for text in lines:
        m = LINE.search(text)
        if not m:
            print("frame-report: not a report: %s" % text)
            ok = False
            continue
        values = dict(kv.split("=", 1) for kv in m.group(3).split())
        if tuple(values) != SETTINGS or "?" in values.values() or values["distance"] != "farther":
            print("frame-report: the settings: %s" % m.group(3))
            ok = False
        if int(m.group(4)) == 0:
            print("frame-report: no frames: %s" % text)
            ok = False
        drawn = max(drawn, int(m.group(14)))
    if lines and drawn == 0:
        print("frame-report: no draw calls in any line")
        ok = False
    for text in lines[:3]:
        print(text)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

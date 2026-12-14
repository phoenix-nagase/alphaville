#!/usr/bin/env python3
"""Checks the frame report a player sends (--frame-report, docs/release.md):
the frame-report test, tests/CMakeLists.txt. Mission 1's flight with
drawdistance=farther and --frame-report 1: at least two lines, each with the
window's size, the preset and every setting that changes a frame's cost at
a value in effect (none unknown, drawdistance=farther), the frames and their rate, the
medians and 90th percentiles of the frame's, the CPU's and the GPU's times,
of the frame's parts (the game's drawing to the swap), of the draw calls and
of the vertices, and the far copies made. The parts add up to no more than
the frame's time at the median, and the CPU's time is not more than the
frame's: each is measured to well under a millisecond (Windows' thread
times once came in 15.6 ms steps).

    tests/frame_report.py WORK
"""

import os
import re
import sys

LINE = re.compile(
    r"alphaville: frame report: (\d+)x(\d+), (.*); (\d+) frames in ([\d.]+) s, ([\d.]+) a second, "
    r"(\d+) in the menus; frame median ([\d.]+) 90% ([\d.]+); cpu median ([\d.]+) 90% ([\d.]+); "
    r"gpu median ([\d.]+) 90% ([\d.]+);((?: \w+ median [\d.]+ 90% [\d.]+;)*) draws median (\d+) 90% (\d+); "
    r"vertices median (\d+) 90% (\d+); farcopies (\d+)$")
PART = re.compile(r" (\w+) median ([\d.]+) 90% ([\d.]+);")
SETTINGS = ("preset", "drawdistance", "mipmapping", "msaa", "vertices", "bilinear", "pixellighting", "depthbuffer",
            "framerate", "widescreen", "trace")
PARTS = ("game", "parse", "far", "upload", "draw", "vram", "readback", "swap")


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
        if tuple(values) != SETTINGS or "?" in values.values() or values["drawdistance"] != "farther":
            print("frame-report: the settings: %s" % m.group(3))
            ok = False
        if int(m.group(4)) == 0:
            print("frame-report: no frames: %s" % text)
            ok = False
        parts = {p[0]: float(p[1]) for p in PART.findall(m.group(14))}
        frame, cpu = float(m.group(8)), float(m.group(10))
        if tuple(parts) != PARTS:
            print("frame-report: the parts: %s" % m.group(14))
            ok = False
        elif sum(parts.values()) > frame * 1.05 + 0.1 or parts["game"] <= 0 or parts["parse"] <= 0:
            print("frame-report: the parts' medians, %.2f ms in all, against a frame of %.2f: %s"
                  % (sum(parts.values()), frame, m.group(14)))
            ok = False
        if cpu > frame * 1.1 + 0.1:
            print("frame-report: the CPU's %.2f ms more than the frame's %.2f" % (cpu, frame))
            ok = False
        drawn = max(drawn, int(m.group(15)))
    if lines and drawn == 0:
        print("frame-report: no draw calls in any line")
        ok = False
    for text in lines[:3]:
        print(text)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

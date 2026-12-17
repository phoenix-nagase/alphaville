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
    r"alphaville: frame report: (\d+)x(\d+)(?: drawn at \d+x\d+)?, (.*); (\d+) frames in ([\d.]+) s, ([\d.]+) a second, "
    r"(\d+) in the menus; frame median ([\d.]+) 90% ([\d.]+); cpu median ([\d.]+) 90% ([\d.]+); "
    r"gpu median ([\d.]+) 90% ([\d.]+);((?: \w+ median [\d.]+ 90% [\d.]+;)*) draws median (\d+) 90% (\d+); "
    r"vertices median (\d+) 90% (\d+); farcopies (\d+)$")
PART = re.compile(r" (\w+) median ([\d.]+) 90% ([\d.]+);")
SETTINGS = ("preset", "resolution", "upscale", "drawdistance", "mipmapping", "msaa", "vertices", "bilinear", "pixellighting", "depthbuffer",
            "framerate", "widescreen", "trace")
PARTS = ("game", "parse", "far", "upload", "draw", "vram", "readback", "swap")


DRAWN = re.compile(r"frame report: \d+x\d+ drawn at (\d+x\d+),")


def main():
    # [--drawn WxH] [--setting KEY=VALUE ...] WORK: the screen drawn at that
    # size and those settings in every line; without --setting, the
    # frame-report test's drawdistance=farther
    args = sys.argv[1:]
    work = args.pop()
    want_drawn = None
    want = {}
    while args:
        flag = args.pop(0)
        if flag == "--drawn":
            want_drawn = args.pop(0)
        elif flag == "--setting":
            key, value = args.pop(0).split("=", 1)
            want[key] = value
        else:
            print("frame-report: unknown argument %s" % flag)
            return 2
    if not want:
        want = {"drawdistance": "farther"}
    lines = []
    with open(os.path.join(work, "output.txt")) as f:
        for text in f:
            if "frame report:" in text:
                lines.append(text.rstrip("\n"))
    # two lines at least; one for --drawn, whose flight a fast computer may
    # fly in a second of the report's
    least = 1 if want_drawn else 2
    ok = len(lines) >= least
    if not ok:
        print("frame-report: %d lines, fewer than %d" % (len(lines), least))
    drawn = 0
    for text in lines:
        m = LINE.search(text)
        if not m:
            print("frame-report: not a report: %s" % text)
            ok = False
            continue
        values = dict(kv.split("=", 1) for kv in m.group(3).split())
        if tuple(values) != SETTINGS or "?" in values.values() or any(values[k] != v for k, v in want.items()):
            print("frame-report: the settings: %s" % m.group(3))
            ok = False
        d = DRAWN.search(text)
        if want_drawn and (not d or d.group(1) != want_drawn):
            print("frame-report: drawn at %s, not %s" % (d.group(1) if d else "?", want_drawn))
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

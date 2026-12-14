#!/usr/bin/env python3
"""Checks the hangar's stat bars after flights (the menus-bars-later tests,
tests/CMakeLists.txt): the campaign played to the hangar before mission 3,
its frames traced (`--trace-menus --trace-motion`, WORK's motion.txt), in a
window wider than 4:3 with the hud setting given.

The flight's HUD set PsyCross's anchors' ranges in the heap, which the
hangar's packets take over once it ends; a range left there kept the stat
bars of one of the game's two buffers out of their moved set (view.c,
alphaville_view_panel_begin), and the bars flickered between the hud
setting's place and the console's, widened to the margins, from frame to
frame. In every frame traced with the bars (acsel_draw_gauges' flat quads,
seven rows from 0x118 down, each and its shade):

  - all fourteen there, their left ends at the window's left edge (the
    margin's columns to the left of the console's) with hud=edges, at the
    console's (0) with hud=center;
  - the same left ends and rows as in the frame before;
  - their labels from 0x10 past that edge.

    tests/hangar_bars.py center|edges WIDTHxHEIGHT WORK
"""

import math
import os
import sys

BAR_ROWS = [0x118 + 0x12 + 0x14 * i for i in range(7)]  # each bar's top edge and its shade's bottom


def frames(path):
    """Each traced frame with bars: (label, sorted [(left, top, bottom)], [label left ends])"""
    label, bars, labels = None, [], []
    with open(path) as f:
        for line in f:
            t = line.split()
            if not t:
                continue
            if t[0] == "S":
                if bars:
                    yield label, sorted(bars), labels
                label, bars, labels = " ".join(t[1:4]), [], []
            elif t[0] == "P" and label is not None:
                n = int(t[5])
                xs = [float(t[6 + 3 * i]) for i in range(n)]
                ys = [float(t[7 + 3 * i]) for i in range(n)]
                if t[2] == "28" and n == 4 and (min(ys) in BAR_ROWS or max(ys) in BAR_ROWS) and max(ys) - min(ys) <= 6:
                    bars.append((min(xs), min(ys), max(ys)))
                elif t[2] in ("64", "65", "66", "67") and n == 1 and (ys[0] in BAR_ROWS or ys[0] - 2 in BAR_ROWS):
                    labels.append(xs[0])
    if bars:
        yield label, sorted(bars), labels


def main(argv):
    hud, size, work = argv[1], argv[2], argv[3]
    w, h = (int(v) for v in size.split("x"))
    margin = math.ceil((320 * (w / h) * 0.75 - 320) / 2)
    left = -margin if hud == "edges" else 0
    failures = []
    seen = changes = misplaced = 0
    lefts = set()
    before = None
    for label, bars, labels in frames(os.path.join(work, "motion.txt")):
        seen += 1
        lefts |= {b[0] for b in bars}
        if len(bars) != 14 or any(b[0] != left for b in bars) or (labels and min(labels) != 0x10 + left):
            misplaced += 1
        if before is not None and bars != before:
            changes += 1
        before = bars
    print(f"hangar-bars: hud={hud} {w}x{h} (margins {margin}): {seen} frames with the stat bars, "
          f"their left ends at {sorted(lefts)}; {misplaced} frames not all fourteen at {left}, "
          f"{changes} frames placed otherwise than the frame before")
    if seen < 50:
        failures.append(f"{seen} frames of the hangar's stat bars traced, too few")
    if misplaced:
        failures.append(f"{misplaced} frames with the bars or their labels not at {left}")
    if changes:
        failures.append(f"{changes} frames with the bars moved from the frame before")
    for f in failures:
        print("hangar-bars: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

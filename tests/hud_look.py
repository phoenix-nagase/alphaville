#!/usr/bin/env python3
"""Checks the HUD while the view turns (docs/refresh-rate.md, "The HUD and
the look") in a flight flown by tests/scripts/hud-look.txt with the logic
at the display's rate (--logic-dt; the hud-look tests), from what --log
drawn prints of each frame drawn:

  - the HUD's middle, which follows the aircraft's nose while the look
    (the right stick) and then the target view (triangle held) turn the
    view, each checked: where it is drawn, with its part of a
    pixel, on the line through the frames before and after to MIDDLE of a
    pixel for nine frames in ten, at the game steps' frames and at those
    between, of the frames it moves in (by under SLOW pixels in two). Of a
    game step's camera at whole pixels, it went on by a pixel more on some
    frames than others (half a pixel off the line), and the look's whole
    units, a pixel and a half;
  - the heading, the pitch and the roll the ladder, the tapes and the radar
    are drawn from: at the game steps' frames no more often a unit off and
    back (the frames before and after both on the other side) than at the
    frames between, and in under OFF_BACK of them, while the camera moves.
    The game's own angles at a game step's frame, cut toward zero, went a
    unit off and back at nearly every game step;
  - the game's state, as --log state prints it, the same as the console's
    logic's in the baseline's run: the view changes nothing of the game.

    tests/hud_look.py WORK
"""

import collections
import os
import re
import sys

DRAWN = re.compile(r"drawn: frame (\d+): (update|between) share \d+ camera .* forward (-?\d+) (-?\d+) (-?\d+) "
                   r".* hud (-?\d+) (-?\d+) (-?\d+) .* nose (\d) (\d) (-?[\d.]+) (-?[\d.]+)")
STATE = re.compile(r"state: frame (\d+): ([0-9a-f]{8})")
MIDDLE = 0.25   # of a pixel
SLOW = 3.0      # pixels in two frames
MOVING = 0.05   # pixels in two frames: the middle moves
OFF_BACK = 0.05
SORTS = ("update", "between")
PARTS = (("the look", 150, 330), ("the target view", 330, 450))  # the game's frames


def percentile(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(len(v) * p))]


def main(work):
    text = open(os.path.join(work, "output.txt"), errors="replace").read()
    rows = [(int(m.group(1)), m.group(2), tuple(int(x) for x in m.groups()[2:5]),
             tuple(int(x) for x in m.groups()[5:8]), m.group(9) == "1" and m.group(10) == "1",
             float(m.group(11)), float(m.group(12))) for m in DRAWN.finditer(text)]
    failures = []
    if len(rows) < 1000:
        return [f"{len(rows)} frames drawn logged, too few (--log drawn)"]
    bends = collections.defaultdict(list)
    moving = collections.Counter()
    off_back = collections.Counter()
    for a, b, c in zip(rows, rows[1:], rows[2:]):
        if a[4] and b[4] and c[4]:
            moved = max(abs(c[5] - a[5]), abs(c[6] - a[6]))
            part = next((p for p, lo, hi in PARTS if lo <= b[0] < hi), None)
            if part and MOVING < moved < SLOW:
                bends[part, b[1]].append(max(abs(b[5] - (a[5] + c[5]) / 2), abs(b[6] - (a[6] + c[6]) / 2)))
        if a[2] == b[2] == c[2]:
            continue  # the camera stands
        moving[b[1]] += 1
        if any((b[3][k] - a[3][k]) * (b[3][k] - c[3][k]) > 0 for k in range(3)):
            off_back[b[1]] += 1
    for part, _, _ in PARTS:
        for sort in SORTS:
            v = bends[part, sort]
            if len(v) < 20:
                failures.append(f"the HUD's middle in {part} at the {sort} frames: {len(v)} frames moving, too few")
                continue
            p90 = percentile(v, 0.9)
            print(f"hud-look: the HUD's middle in {part} at the {sort} frames: {len(v)} frames, nine in ten "
                  f"{p90:.3f} of a pixel or less off the line through the frames before and after")
            if p90 > MIDDLE:
                failures.append(f"the HUD's middle in {part} at the {sort} frames: nine in ten up to "
                                f"{p90:.3f} of a pixel off the line, more than {MIDDLE}")
    share = {s: off_back[s] / max(moving[s], 1) for s in SORTS}
    print(f"hud-look: the HUD's angles a unit off and back: {off_back['update']} of {moving['update']} "
          f"game steps' frames ({share['update']:.1%}), {off_back['between']} of {moving['between']} "
          f"between ({share['between']:.1%})")
    if moving["update"] < 100:
        failures.append(f"{moving['update']} game steps' frames with the camera moving, too few")
    if share["update"] > OFF_BACK or share["update"] > share["between"] + 0.02:
        failures.append(f"the HUD's angles went a unit off and back at {share['update']:.1%} of the "
                        f"game steps' frames ({share['between']:.1%} between)")
    states = STATE.findall(text)
    baseline = STATE.findall(open(os.path.join(work, "baseline.txt"), errors="replace").read())
    if len(states) < 10 or states != baseline[:len(states)] or len(baseline) < len(states):
        first = next((i for i, (x, y) in enumerate(zip(states, baseline)) if x != y), None)
        failures.append(f"the game's state is not the console's logic's ({len(states)} states, "
                        f"{len(baseline)} in the baseline; first differing at "
                        f"{states[first][0] if first is not None else '-'})")
    else:
        print(f"hud-look: the game's state the console's logic's, {len(states)} states")
    return failures


if __name__ == "__main__":
    failures = main(sys.argv[-1])
    for f in failures:
        print("hud-look: " + f, file=sys.stderr)
    sys.exit(1 if failures else 0)

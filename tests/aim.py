#!/usr/bin/env python3
"""Checks the aim at the logic's time (docs/architecture.md, "The aim"):
the gun's lead mark, the first target box and the missiles' targets
(--log aim) of a flight with logic steps of N/D, the scripts' lines at the
game's steps (--pad-steps), against the same flight with the console's
logic (the baseline: the game's state the same at each --log state),
and the missiles' and the actors' places as the
frames draw them (--trace-fine with --log placed).

- The lead mark, while there is a target (the entry the round's flight
  to it in game steps old, the oldest of the ring's LEAD_FRAMES past
  them): at a whole time
  the console's at that game step, to the pixel; between two whole times
  where the console's two frames place it, the frame's part of the way,
  within LEAD_SLACK pixels and LEAD_SHARE of the mark's move over the game
  step. The slack is the whole pixels the mark is drawn at (the frame's
  and the console's two); the share the projection's curve over a step (a
  point turned by the step's turn moves on an arc, not the chord). A step
  in which the round's flight to the target changes by a game step is left
  out: the game reads another entry of its ring and the mark jumps; so is a
  step the player's aircraft was left to the game's step in (a hit's kick
  on its rates, the controls handed to the player at the flight's start:
  it turns at once in the game's step, as on the console, and the mark
  and the boxes with it), and one whose mark is off the screen at either
  end (not seen; far off it, where the point ahead nears the camera's
  plane, the projection curves most). A mark
  that ran on with the frames drawn (the game keeps a point of its ring
  each frame drawn) was off by most of its move in a step.
- The first target box: at a whole time the console's to BOX_WHOLE pixels
  (its corner with its part of a pixel) but in BOX_ENTERING whole times
  after it comes on the screen; between two whole times where the
  console's two frames place it within BOX_SLACK pixels and BOX_SHARE of
  its move over the step, but in a step the player's aircraft was left to
  the game's step in (above). The slack is the curve of the projection over
  a step (a target passing close, its box 53 pixels across the screen in a
  step, 0.114 of that off the line in mission 5) and the parts of a pixel
  the frames are drawn at (a box at the
  game's whole pixel, its part lost where the game's projection from the
  camera's whole angles was more than a pixel and a half from the
  scene's, was up to 1.9 pixels off: src/game/replace/dat00/hud_targets.c,
  markers_part).
- Each missile with a target, in each frame between two whole times: no
  further from its target, as the frame draws the two, than the farther of
  the game's two steps put them, and no nearer than the nearest the two
  come on their steps' lines less MISSILE_PASS of the step's move toward
  the target (the nearest is between the steps for a missile that passes
  its target): the two are drawn at the same time, each on its step's
  line, so the missile closes in on its target as it does at the steps
  and reaches it in the frame its step does. The hits
  are printed: at the last frame before the game's step removes the
  missile, how far it was drawn from its target.

tests/CMakeLists.txt, the aim tests.

    tests/aim.py N/D [--kicked] [--hits] WORK

--kicked: a hit kicks the player's aircraft in the flight (the step left
out above). --hits: a missile hits.
"""

import collections
import math
import os
import re
import sys
from fractions import Fraction

LEFT = re.compile(r"aim: step (\d+): the player's aircraft (kicked by a hit|left to the game's step)")
LINE = re.compile(r"aim: frame (\d+) logic ([\d.]+) shows ([-\d.]+) lead (\d) (-?\d+) (-?\d+) steps (-?\d+) "
                  r"box (-?\d+) ([-\d.]+) ([-\d.]+)")
STATE = re.compile(r"alphaville: state: frame (\d+): ([0-9a-f]+)")
TARGETS = re.compile(r"aim: frame (\d+) missiles((?: \d+:\d+)*)")
LEAD_FRAMES = 24      # hud_lead_len
LEAD_SLACK = 2.0      # pixels
LEAD_SHARE = 0.12     # of the mark's move in the game step
SCREEN = (160, 120)   # pixels from the middle of the screen to its sides
BOX_WHOLE = 0.05      # pixels
BOX_ENTERING = 4      # game steps
BOX_SLACK = 0.25    # pixels
BOX_SHARE = 0.12
MISSILE_PASS = 1.0    # of the closing in the step
NEAR = 1e-3


def parse(text):
    out = []
    for m in LINE.finditer(text):
        g = m.groups()
        out.append({"logic": float(g[1]), "shows": float(g[2]), "drawn": g[3] == "1",
                    "lead": (int(g[4]), int(g[5])), "steps": int(g[6]), "box": int(g[7]),
                    "corner": (float(g[8]), float(g[9]))})
    return out


def missiles(text, fine):
    """(frames between, most past the farther step's distance, most of the
    step's move toward the target nearer than the nearest on the steps'
    lines) of the missiles with targets."""
    targets = {int(m[1]): dict(tuple(map(int, p.split(":"))) for p in m[2].split())
               for m in TARGETS.finditer(text)}
    drawn, seated = collections.defaultdict(dict), collections.defaultdict(dict)
    for line in fine.splitlines():
        w = line.split()
        if len(w) < 7 or w[0] not in ("drawn", "seated") or w[2] not in ("missile", "actor"):
            continue
        (drawn if w[0] == "drawn" else seated)[(w[2], int(w[3][:-1]))][round(float(w[1]), 6)] = \
            tuple(float(x) for x in w[4:7])
    n, farther, nearer = 0, 0.0, 0.0
    for frame, these in targets.items():
        for slot, actor in these.items():
            sm, sa = seated[("missile", slot)], seated[("actor", actor)]
            if not all(t in s for t in (frame, frame + 1) for s in (sm, sa)):
                continue
            r0 = [m - a for m, a in zip(sm[frame], sa[frame])]
            r1 = [m - a for m, a in zip(sm[frame + 1], sa[frame + 1])]
            d0, d1, move = math.hypot(*r0), math.hypot(*r1), math.dist(r0, r1)
            # the nearest the two come on their steps' lines: a missile
            # passing its target is nearest it between the steps
            u = min(1.0, max(0.0, -sum(x * (y - x) for x, y in zip(r0, r1)) / move ** 2)) if move else 0.0
            nearest = math.hypot(*[x + (y - x) * u for x, y in zip(r0, r1)])
            dm, da = drawn[("missile", slot)], drawn[("actor", actor)]
            for t in dm:
                if frame < t < frame + 1 and t in da:
                    d = math.dist(dm[t], da[t])
                    n += 1
                    farther = max(farther, d - max(d0, d1))
                    nearer = max(nearer, (nearest - d) / max(move, 1))
    return n, farther, nearer


def hits(text, fine):
    """The missiles that hit (their slot empty the game step after one at
    which they had a target within two of the step's closings): for each,
    the distance to the target as the frames between drew the two at the
    last of them, of the step's closing. The game's step tests the hit (a
    target nearer than a step's flight), so the missile is drawn closing
    in until the frame of the step that removes it: a share of the last
    step's closing at the last frame before, never past the target."""
    targets = {int(m[1]): dict(tuple(map(int, p.split(":"))) for p in m[2].split())
               for m in TARGETS.finditer(text)}
    drawn, seated = collections.defaultdict(dict), collections.defaultdict(dict)
    for line in fine.splitlines():
        w = line.split()
        if len(w) < 7 or w[0] not in ("drawn", "seated") or w[2] not in ("missile", "actor"):
            continue
        (drawn if w[0] == "drawn" else seated)[(w[2], int(w[3][:-1]))][round(float(w[1]), 6)] = \
            tuple(float(x) for x in w[4:7])
    out = []
    for frame, these in targets.items():
        for slot, actor in these.items():
            sm, sa = seated[("missile", slot)], seated[("actor", actor)]
            if frame - 1 not in sm or frame not in sm or frame + 1 in sm or frame not in sa or frame - 1 not in sa:
                continue
            d0, d1 = math.dist(sm[frame - 1], sa[frame - 1]), math.dist(sm[frame], sa[frame])
            closing = d0 - d1
            if closing <= 0 or d1 > 2 * closing:
                continue  # not a hit: run out, or turned away
            dm, da = drawn[("missile", slot)], drawn[("actor", actor)]
            last = [t for t in dm if frame < t < frame + 1 and t in da]
            if last:
                t = max(last)
                out.append((frame, math.dist(dm[t], da[t]) / closing, d1 / closing, t - frame))
    return out


def check(dt, work):
    def read(name):
        path = os.path.join(work, name)
        return open(path, errors="replace").read() if os.path.exists(path) else None

    text = read("output.txt")
    run, base = parse(text), parse(read("baseline.txt"))
    by_step = {round(e["logic"]): e for e in base}
    first_box = {}
    for e in base:
        if e["box"] >= 0 and e["box"] not in first_box:
            first_box[e["box"]] = round(e["logic"])
    failures = []
    # the gate: the same game as the console's logic
    states = [dict(STATE.findall(t)) for t in (text, read("baseline.txt"))]
    same = sum(states[0][k] == v for k, v in states[1].items() if k in states[0])
    if same < len(states[1]) or same < 20:
        failures.append(f"{same} of {len(states[1])} game steps the console's logic's")
    left = {int(k): why for k, why in LEFT.findall(text)}
    off_screen = kicks = lefts = boxes_left = 0
    whole = between = moving = jumps = box_whole = box_between = entering = 0
    lead_whole = lead_share = box_most = box_share = 0.0
    lead_off = box_off = box_whole_off = 0
    for e in run:
        if abs(e["shows"] - e["logic"]) > NEAR:
            continue  # a cut, or not at the logic's time
        n = math.floor(e["logic"] + NEAR)
        f = e["logic"] - n
        a, b = by_step.get(n), by_step.get(n + 1)
        if not a:
            continue
        aimed = a["steps"] >= 0 and e["drawn"] and a["drawn"]
        if f < NEAR:
            if aimed:
                whole += 1
                lead_whole = max(lead_whole, math.dist(e["lead"], a["lead"]))
            if e["box"] == a["box"] >= 0:
                d = math.dist(e["corner"], a["corner"])
                if d > BOX_WHOLE and n - first_box.get(a["box"], -99) < BOX_ENTERING:
                    entering += 1
                else:
                    box_whole += 1
                    box_whole_off += d > BOX_WHOLE
            continue
        if not b:
            continue
        lead = False
        if aimed and b["steps"] >= 0:
            if min(a["steps"], LEAD_FRAMES + 1) != min(b["steps"], LEAD_FRAMES + 1):
                jumps += 1
            elif n in left:
                kicks += left[n].startswith("kicked")
                lefts += not left[n].startswith("kicked")
            elif not all(abs(m[0]) <= SCREEN[0] and abs(m[1]) <= SCREEN[1] for m in (a["lead"], b["lead"])):
                off_screen += 1
            else:
                lead = True
        if lead:
            move = math.dist(a["lead"], b["lead"])
            between += 1
            moving += move > 0
            d = math.dist(e["lead"], [x + (y - x) * f for x, y in zip(a["lead"], b["lead"])])
            lead_share = max(lead_share, max(0.0, d - LEAD_SLACK) / move if move else 0.0)
            lead_off += d > LEAD_SLACK + LEAD_SHARE * move
        if e["box"] == a["box"] == b["box"] >= 0 and n in left:
            boxes_left += 1
        elif e["box"] == a["box"] == b["box"] >= 0:
            box_between += 1
            move = math.dist(a["corner"], b["corner"])
            d = math.dist(e["corner"], [x + (y - x) * f for x, y in zip(a["corner"], b["corner"])])
            box_most = max(box_most, d)
            box_share = max(box_share, max(0.0, d - BOX_SLACK) / move if move else 0.0)
            box_off += d > BOX_SLACK + BOX_SHARE * move
    if whole < 10 or between < 20 or moving < 10 or box_between < 40:
        failures.append(f"{whole} marks at a whole time and {between} between ({moving} moving), {box_between} "
                        f"boxes between: too few to tell")
    if lead_whole > 0:
        failures.append(f"at a whole time the mark {lead_whole:.1f} pixels from the console's")
    if lead_off:
        failures.append(f"between the whole times {lead_off} marks further from where the console's frames place "
                        f"them than {LEAD_SLACK} pixels and {LEAD_SHARE} of their move")
    if box_whole_off:
        failures.append(f"at a whole time {box_whole_off} boxes further from the console's than {BOX_WHOLE} pixels")
    if box_off:
        failures.append(f"between the whole times {box_off} boxes further from where the console's frames place "
                        f"them than {BOX_SLACK} pixels and {BOX_SHARE} of their move")
    print(f"aim: the lead mark at {whole} whole times the console's (within {lead_whole:.0f} pixels), in "
          f"{between} frames between ({moving} moving, {jumps} more jumping, {kicks} kicked by a hit, {lefts} more left to the game's step, {off_screen} off the screen) where the console's frames place it within {LEAD_SLACK} "
          f"pixels and {lead_share:.3f} of its move; the box at {box_whole} whole times the console's "
          f"({entering} more coming on the screen), in {box_between} frames between ({boxes_left} more left to the game's step) within {box_most:.2f} "
          f"pixels, {BOX_SLACK} and {box_share:.3f} of its move")
    fine = read("fine.txt")
    if fine is not None:
        n, farther, nearer = missiles(text, fine)
        if n < 20:
            failures.append(f"{n} frames between with a missile toward its target: too few to tell")
        elif farther > 0 or nearer > MISSILE_PASS:
            failures.append(f"a missile {farther:.0f} further from its target than at the steps around, or "
                            f"{nearer:.2f} of the step's move nearer")
        print(f"aim: in {n} frames between a missile toward its target, {farther:.0f} further from it than the "
              f"farther of the game's steps around and {nearer:.2f} of the step's move nearer than the nearest on "
              f"their lines")
        hit = hits(text, fine)
        if "--hits" in sys.argv and not hit:
            failures.append("no missile hit (--hits)")
        if hit:
            print(f"aim: {len(hit)} missiles hit, the last frame before each drawing them "
                  + ", ".join(f"{h[1]:.2f}" for h in hit) + " of the step's closing apart (the game's step: "
                  + ", ".join(f"{h[2]:.2f}" for h in hit) + "), at the step's part "
                  + ", ".join(f"{h[3]:.2f}" for h in hit))
    return failures


def main():
    failures = check(Fraction(sys.argv[1]), sys.argv[-1])
    if "--kicked" in sys.argv and "aircraft kicked by a hit" not in open(os.path.join(sys.argv[-1], "output.txt")).read():
        failures.append("no hit kicked the player's aircraft (--kicked)")
    for f in failures:
        print("aim: " + f)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

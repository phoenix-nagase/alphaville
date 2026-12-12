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
  - the HUD's other parts, from what --log hud prints of each packet drawn
    (its name and its place with its part of a pixel), in the frames the
    view is turned in: the corners (the gauges, the radar with its
    contacts, the map, held by their anchors) at their whole pixels; and those that move, by the
    group (the tapes' strips, numbers and clipping areas, the ladder's
    rungs and numbers, the arrow toward a target, the ring's pointer, the
    gunsight's parts), on the line through the frames before and after to
    PART of a pixel for nine frames in ten, at the game steps' frames and
    at those between. The corners went on by the middle's part of a pixel
    and back a pixel at each of its whole pixels, the clipping areas moved
    by whole pixels only, the ladder's rungs, the tapes and the arrow were
    placed at whole pixels by their angles and readouts, the arrow and the
    pointer from the newest poses: half a pixel off the line;
  - the heading, the pitch and the roll the ladder, the tapes and the radar
    are drawn from: at the game steps' frames no more often a unit off and
    back (the frames before and after both on the other side) than at the
    frames between, and in under OFF_BACK of them, while the camera moves.
    The game's own angles at a game step's frame, cut toward zero, went a
    unit off and back at nearly every game step;
  - the game's state, as --log state prints it, the same as the console's
    logic's in the baseline's run: the view changes nothing of the game.

With lead (the hud-lead test, tests/scripts/hud-lead.txt: mission 5, a
target ahead), the gunsight's lead ring, the arrow and the ring's pointer
in every frame, turned or not, each to PART of a pixel of the line, the
lead ring but where the round's flight to the target (--log aim) changes
by a game step (the game reads another entry of its ring and the mark
jumps, as the aim tests allow): the lead mark was projected from the
aircraft's whole place and angles at whole pixels; and the game's state.

    tests/hud_look.py [lead] WORK
"""

import collections
import os
import re
import sys

DRAWN = re.compile(r"drawn: frame (\d+): (update|between) share \d+ camera .* forward (-?\d+) (-?\d+) (-?\d+) "
                   r".* hud (-?\d+) (-?\d+) (-?\d+) .* nose (\d) (\d) (-?[\d.]+) (-?[\d.]+)")
STATE = re.compile(r"state: frame (\d+): ([0-9a-f]{8})")
AIM = re.compile(r"aim: frame (\d+) logic [\d.]+ shows [-\d.]+ lead \d -?\d+ -?\d+ steps (-?\d+)")
HUD = re.compile(r"hud: frame (\d+): (update|between) share \d+ turned (\d) nose \d (-?[\d.]+) (-?[\d.]+) parts(.*)")
MIDDLE = 0.25   # of a pixel
SLOW = 3.0      # pixels in two frames
MOVING = 0.05   # pixels in two frames: the middle moves
OFF_BACK = 0.05
SORTS = ("update", "between")
PART = 0.25     # of a pixel
CORNERS = ("gauge.", "radar.", "map.")  # held by their anchors
GROUPS = (("the tapes", ("spd.", "alt.", "hdg.")), ("the ladder", ("ladder", "ladder_flat")),
          ("the arrow", ("arrow.",)), ("the ring's pointer", ("ring_ptr.",)), ("the gunsight", ("sight.",)))
GROUPS_NEEDED = ("the tapes", "the ladder")  # in every flight: the others as they are drawn
PARTS = (("the look", 150, 330), ("the target view", 330, 450))  # the game's frames


def percentile(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(len(v) * p))]


def hud_parts(text):
    """The frames --log hud printed: (frame, sort, turned, {part: (x, y)})"""
    rows = []
    for m in HUD.finditer(text):
        t = m.group(6).split()
        rows.append((int(m.group(1)), m.group(2), m.group(3) == "1",
                     {t[i]: (float(t[i + 1]), float(t[i + 2])) for i in range(0, len(t) - 2, 3)}))
    return rows


def check_parts(text, failures, every=False, groups=GROUPS, needed=GROUPS_NEEDED, frames=PARTS, ages=None,
                fewest=20):
    """every: the frames not turned too, and no corners; ages: the lead's
    by the game's frames, the lead ring left out where it changes"""
    rows = hud_parts(text)
    if len(rows) < 1000:
        failures.append(f"{len(rows)} frames' HUD parts logged, too few (--log hud)")
        return
    bends = collections.defaultdict(list)
    corners = off = 0
    for a, b, c in zip(rows, rows[1:], rows[2:]):
        if not (every or a[2] and b[2] and c[2]) or not any(lo <= b[0] < hi for _, lo, hi in frames):
            continue
        for name, (x, y) in b[3].items():
            if name.startswith(CORNERS) and not every:
                corners += 1
                off += x != int(x) or y != int(y)
                continue
            group = next((g for g, starts in groups if name.startswith(starts)), None)
            if not group or name not in a[3] or name not in c[3]:
                continue
            if ages is not None and name.startswith("sight.") and len({ages.get(a[0]), ages.get(c[0])}) > 1:
                continue
            (ax, ay), (cx, cy) = a[3][name], c[3][name]
            if MOVING < max(abs(cx - ax), abs(cy - ay)) < SLOW:
                bends[group, b[1]].append(max(abs(x - (ax + cx) / 2), abs(y - (ay + cy) / 2)))
    if not every:
        print(f"hud-look: the HUD's corners in the turned view: {off} of {corners} places off the whole pixels")
        if corners < 1000 or off:
            failures.append(f"the HUD's corners: {off} of {corners} places in the turned view off the whole pixels")
    for group, _ in groups:
        for sort in SORTS:
            v = bends[group, sort]
            if len(v) < fewest:
                if group in needed:
                    failures.append(f"{group} at the {sort} frames: {len(v)} places moving, too few")
                continue
            p90 = percentile(v, 0.9)
            print(f"hud-look: {group} at the {sort} frames: {len(v)} places, nine in ten {p90:.3f} of a pixel "
                  f"or less off the line through the frames before and after")
            if p90 > PART:
                failures.append(f"{group} at the {sort} frames: nine in ten up to {p90:.3f} of a pixel off "
                                f"the line, more than {PART}")


LEAD_GROUPS = (("the lead ring", ("sight.ring", "sight.lead")), ("the arrow", ("arrow.",)),
               ("the ring's pointer", ("ring_ptr.",)))


def check_state(text, work, failures):
    states = STATE.findall(text)
    baseline = STATE.findall(open(os.path.join(work, "baseline.txt"), errors="replace").read())
    if len(states) < 10 or states != baseline[:len(states)] or len(baseline) < len(states):
        first = next((i for i, (x, y) in enumerate(zip(states, baseline)) if x != y), None)
        failures.append(f"the game's state is not the console's logic's ({len(states)} states, "
                        f"{len(baseline)} in the baseline; first differing at "
                        f"{states[first][0] if first is not None else '-'})")
    else:
        print(f"hud-look: the game's state the console's logic's, {len(states)} states")


def lead(work):
    text = open(os.path.join(work, "output.txt"), errors="replace").read()
    failures = []
    ages = {}
    for m in AIM.finditer(text):
        ages.setdefault(int(m.group(1)), int(m.group(2)))
    if len(ages) < 100:
        failures.append(f"{len(ages)} frames' aim logged, too few (--log aim)")
    check_parts(text, failures, every=True, groups=LEAD_GROUPS, needed=("the lead ring",),
                frames=(("the flight", 0, 1 << 30),), ages=ages, fewest=10)
    check_state(text, work, failures)
    return failures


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
    check_parts(text, failures)
    check_state(text, work, failures)
    return failures


if __name__ == "__main__":
    failures = lead(sys.argv[-1]) if "lead" in sys.argv[1:-1] else main(sys.argv[-1])
    for f in failures:
        print("hud-look: " + f, file=sys.stderr)
    sys.exit(1 if failures else 0)

#!/usr/bin/env python3
"""Checks the logic stepped by the clock (docs/architecture.md, "The
clock"): a run with framerate=deltatime, or with a development build's
--logic-dt N/D, against the same flight with the console's logic (the
baseline).

- The game is the same: its state, as --log state prints it, and its
  camera at each of the game's steps, as --log camera does (when logged),
  are the same in both runs, whatever the logic step's length: the game's
  own step runs once for each game step the clock completes. With steps
  shorter than the game's the player's aircraft takes the controls in each
  logic step (docs/architecture.md, "The player on the clock"), so this
  holds while the controls do not change within a game step: all through
  a flight whose script's lines are applied at the game's steps
  (--pad-steps), and otherwise up to the
  first game step that was not the game's own, which the run names at its
  quit; from there the player's aircraft is held to the bounds of
  tests/player.py (--log player in both runs). The camera's lines are
  then compared to within NEAR of each number: the look's turn is eased
  by the logic step, in fractions of the units the game's frame eases it
  by.
- The clocks agree (--log clock): both runs say the same step counts at
  the same multiples of 30 and set by the game to the same values, in the
  same order; with steps of 1 at the same times, with others each within
  one game step (a 30th of a second), or one logic step if that is longer,
  of the console's time.
- The steps add up: the logic steps times their length are the game's
  steps; with steps shorter than the game's a frame is drawn for each, the
  game's steps apart by the same count of frames, and with steps of 1 or
  longer one frame for each of the game's.
- The frames between follow the clock (--log drawn, steps of 1/N): an
  update's frame at share 0, those between at the clock's fraction, and
  the camera a share of the way further each frame, unless the view cut.
- With the display's steps (N/D "display": framerate=deltatime's own, or a
  development build's --logic-dt display:..., each frame's step its own
  length), the same game and the clocks within a game step; the steps add
  up: the logic's clock, said at the quit, at the game's steps; a frame
  drawn for each logic step, each of the game's steps in one call of the
  game's frame (the gate that ends a call before the step that will
  complete a game step, by that step's own length), none longer than a
  game step and at most 32 to a game step.

tests/CMakeLists.txt, the logic tests.

    tests/logic.py [N/D] WORK

N/D is the logic step the run was given, or "display"; without it, what
its clock's lines say (a half under --fast with framerate=deltatime alone).
"""

import math
import os
import re
import sys
from fractions import Fraction

STATE = re.compile(r"state: frame (\d+): ([0-9a-f]{8})")
CAMERA = re.compile(r"camera: [\d.]+ s: (frame \d+: .*)")
CLOCK = re.compile(r"clock: (\w+) (at|set) (-?\d+): time ([\d.]+) dt (\d+)/(\d+)")
DRAWN = re.compile(r"drawn: frame (\d+): (update|between) share (\d+) camera (-?\d+) (-?\d+) (-?\d+) ")
FRAMES = re.compile(r"develop: (\d+) frames drawn for (\d+) of the flight's;(.*)")
STEPS = re.compile(r"develop: (\d+) logic steps for (\d+) of the flight's")
TOTAL = re.compile(r"the logic's clock at ([\d.]+) game steps; the display's frames on time (\d+), measured (\d+), "
                   r"waits (\d+), capped at a game step (\d+), the shortest (\d+); calls of the game's frame with no game "
                   r"step (\d+)")
OTHER = re.compile(r"left to the game's step \d+; the first of those at step (-?\d+)")
NEAR = 64  # of a camera line's numbers: directions of length 4096, places in 2048ths


def camera_near(a, b):
    """Two camera lines, the same but for numbers within NEAR."""
    x, y = re.split(r"(-?\d+)", a), re.split(r"(-?\d+)", b)
    if len(x) != len(y) or x[0::2] != y[0::2]:
        return False
    return all(abs(int(p) - int(q)) <= NEAR for p, q in zip(x[1::2], y[1::2]))


def clocks(text, dt_one):
    """The clock's lines as (count, at or set, value, time). A count the
    game set to 0 is at 0 at once only when the step that set it ends on a
    whole game step: left out unless the steps are the game's."""
    out = []
    for m in CLOCK.finditer(text):
        name, kind, value, time = m.group(1), m.group(2), int(m.group(3)), float(m.group(4))
        if kind == "at" and value == 0 and not dt_one:
            continue
        out.append((name, kind, value, time))
    return out


def drawn(text, dt):
    """The rules for the frames drawn with logic steps of 1/N."""
    frames = [(int(m.group(1)), m.group(2), int(m.group(3)), tuple(int(x) for x in m.groups()[3:6]))
              for m in DRAWN.finditer(text)]
    n = dt.denominator
    failures = []
    # from the first update's frame on, N frames for each
    while frames and frames[0][1] != "update":
        frames.pop(0)
    if len(frames) < 100 * n:
        return [f"{len(frames)} frames drawn logged, too few (--log drawn)"]
    want = [("update", 0)] + [("between", k * 4096 // n) for k in range(1, n)]
    got = [(f[1], f[2]) for f in frames[:10 * n]]
    if any(s != want[i % n] for i, s in enumerate(got)):
        failures.append(f"the frames' shares are {got[:2 * n]}, not {want} for each update")
    even = cuts = 0
    for k in range(0, len(frames) - n, n):
        a, b = frames[k], frames[k + n]
        if a[1] != "update" or b[1] != "update":
            failures.append(f"frame {a[0]}: the frames are not {n} for each of the game's steps")
            break
        whole = math.dist(a[3], b[3])
        steps = [math.dist(frames[k + j][3], frames[k + j + 1][3]) for j in range(n)]
        if whole < 1000:
            continue
        if all(abs(s - whole / n) <= whole / (2 * n) for s in steps):
            even += 1
        else:
            cuts += 1  # the view cut: the newest drawn at the next update's frame
    if cuts > max(12, even // 20):
        failures.append(f"{cuts} cuts in the camera's motion against {even} steps moved evenly")
    if even < 100:
        failures.append(f"the camera moved evenly over {even} of the game's steps, too few to tell")
    print(f"logic: the camera moved evenly over {even} of the game's steps, cut at {cuts}")
    return failures


def check(text, base, dt=None, display=False):
    """The checks of a run's output (text) against the baseline's, with
    logic steps of dt (None: what the clock's lines say) or the display's
    own (display): the failures, what was measured printed."""
    failures = []

    said = {Fraction(int(m.group(5)), int(m.group(6))) for m in CLOCK.finditer(text)}
    # a call of the game's frame whose first step would complete no game
    # step ends it at the next whole time: the flight's first, a step of 1
    # where the clock stood at a whole time
    if len(said) > 1:
        said.discard(Fraction(1))
    if display:
        if not said or max(said) > 1 or min(said) < Fraction(1, 32):
            failures.append(f"the display's steps are from {min(said, default=0)} to {max(said, default=0)}, "
                            f"not from 1/32 to 1")
        print(f"logic: the display's steps, {len(said)} lengths from {min(said, default=0)} to "
              f"{max(said, default=0)} in the clock's lines")
        # the rules for steps shorter than the game's, bounds a game step
        dt = Fraction(1, 2)
    elif dt is None:
        if len(said) != 1:
            print(f"logic: the clock's lines give the steps {sorted(said)}, not one length (--log clock)")
            return None
        dt = said.pop()
    elif said - {dt} and not display:
        failures.append(f"the clock's steps are {sorted(said)}, not {dt}")
    if {Fraction(int(m.group(5)), int(m.group(6))) for m in CLOCK.finditer(base)} - {Fraction(1)}:
        failures.append("the baseline's logic steps are not the game's")

    # The game is the same: all through, or up to the first game step
    # that took a change of the controls within it.
    other = OTHER.search(text)
    until = int(other.group(1)) if other and dt < 1 else -1
    states, base_states = STATE.findall(text), STATE.findall(base)
    if until >= 0:
        states = [s for s in states if int(s[0]) < until]
        base_states = [s for s in base_states if int(s[0]) < until]
    if len(base_states) < 5:
        failures.append(f"{len(base_states)} states logged, too few (--log state)")
    if states != base_states:
        k = next((i for i, (a, b) in enumerate(zip(states, base_states)) if a != b),
                 min(len(states), len(base_states)))
        failures.append(f"the game's state differs from the console's logic's, from state {k} of "
                        f"{len(base_states)} on: {states[k:k + 1]} against {base_states[k:k + 1]}")
    cameras, base_cameras = CAMERA.findall(text), CAMERA.findall(base)
    if until >= 0:
        frame = lambda line: int(line.split()[1].rstrip(":"))
        cameras = [c for c in cameras if frame(c) < until]
        base_cameras = [c for c in base_cameras if frame(c) < until]
    same = cameras == base_cameras if dt >= 1 else (
        len(cameras) == len(base_cameras) and all(camera_near(a, b) for a, b in zip(cameras, base_cameras)))
    if not same:
        k = next((i for i, (a, b) in enumerate(zip(cameras, base_cameras))
                  if (a != b if dt >= 1 else not camera_near(a, b))),
                 min(len(cameras), len(base_cameras)))
        failures.append(f"the camera differs from the console's logic's, from line {k} on")
    if until >= 0:
        # from there, the player's aircraft within its bounds
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import player
        line, bound_failures = player.bounds(player.steps(text), player.steps(base))
        print("logic: the game's own up to step %d; then %s" % (until, line))
        failures += bound_failures

    # The clocks agree.
    events, base_events = clocks(text, dt == 1), clocks(base, dt == 1)
    late = 0.0
    if len(base_events) < 10:
        failures.append(f"{len(base_events)} lines of the clock, too few (--log clock)")
    if [e[:3] for e in events] != [e[:3] for e in base_events]:
        k = next((i for i, (a, b) in enumerate(zip(events, base_events)) if a[:3] != b[:3]),
                 min(len(events), len(base_events)))
        failures.append(f"the clock's lines differ from the console's logic's, from line {k} of "
                        f"{len(base_events)} on: {events[k:k + 1]} against {base_events[k:k + 1]}")
    else:
        allowed = 0 if dt == 1 and not display else max(1.0, float(dt)) + 0.001
        for e, b in zip(events, base_events):
            late = max(late, abs(e[3] - b[3]))
            if abs(e[3] - b[3]) > allowed:
                failures.append(f"{e[0]} {e[1]} {e[2]} at the time {e[3]}, {b[3]} with the console's "
                                f"logic: more than {allowed:.2f} game steps apart")
                break

    # The steps add up.
    steps, frames, total = STEPS.search(text), FRAMES.search(text), TOTAL.search(text)
    if not steps or not frames or not total:
        failures.append("no count of the logic steps or of the frames at the quit")
    elif display:
        count, updates = int(steps.group(1)), int(steps.group(2))
        drawn_frames, time = int(frames.group(1)), float(total.group(1))
        # (the quit comes within a game step, which the clock has completed)
        if not updates <= time < updates + 2:
            failures.append(f"the logic's clock at {time} game steps for {updates} of the game's")
        if abs(drawn_frames - count) > 1:
            failures.append(f"{drawn_frames} frames drawn for {count} logic steps, not one each")
        spread = {int(n): int(c) for c, n in re.findall(r"(\d+) in (\d+)", frames.group(3))}
        if max(spread, default=0) > 32:
            failures.append(f"a game step took {max(spread)} logic steps, more than 32")
        calls = sum(spread.values())
        if int(total.group(7)):
            failures.append(f"{total.group(7)} calls of the game's frame ran no game step")
        if abs(calls - updates) > 1:
            failures.append(f"{calls} calls of the game's frame ran a game step for {updates} of the game's: "
                            f"not one each")
        print(f"logic: {count} logic steps of the display's for {updates} of the game's, the clock at "
              f"{time:.4f}, {drawn_frames} frames drawn, from {min(spread, default=0)} to "
              f"{max(spread, default=0)} for each of the game's steps; frames on time {total.group(2)}, "
              f"measured {total.group(3)}, waits {total.group(4)}, capped at a game step {total.group(5)}, "
              f"the shortest {total.group(6)}")
    else:
        count, updates = int(steps.group(1)), int(steps.group(2))
        drawn_frames = int(frames.group(1))
        if abs(count * dt - updates) > max(1, dt) + 1:
            failures.append(f"{count} logic steps of {dt} for {updates} of the game's")
        if dt < 1:
            if abs(drawn_frames - count) > 1:
                failures.append(f"{drawn_frames} frames drawn for {count} logic steps, not one each")
            spread = {int(n) for _, n in re.findall(r"(\d+) in (\d+)", frames.group(3))}
            whole = math.floor(1 / dt)
            if spread - {whole, whole + 1}:
                failures.append(f"the game's steps took {sorted(spread)} logic steps each, not {1 / dt} or so")
        elif drawn_frames != updates:
            failures.append(f"{drawn_frames} frames drawn for {updates} of the game's steps, not one each")
        print(f"logic: {count} logic steps of {dt} for {updates} of the game's, {drawn_frames} frames drawn")
    if DRAWN.search(text) and dt < 1 and dt.numerator == 1 and not display:
        failures += drawn(text, dt)

    print(f"logic: {len(states)} states and {len(cameras)} camera lines as the console's logic's; "
          f"{len(events)} lines of the clock, at most {late:.3f} game steps from its times")
    return failures


def main():
    args = sys.argv[1:]
    display = len(args) > 1 and args[0] == "display"
    if display:
        args.pop(0)
    dt = Fraction(args.pop(0)) if len(args) > 1 else None
    work = args[0]
    text = open(os.path.join(work, "output.txt"), errors="replace").read()
    base = open(os.path.join(work, "baseline.txt"), errors="replace").read()
    failures = check(text, base, dt, display)
    if failures is None:
        return 1
    for f in failures:
        print("logic: " + f)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

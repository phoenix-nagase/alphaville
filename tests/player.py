#!/usr/bin/env python3
"""Checks the player's aircraft on the logic's clock (docs/architecture.md,
"The player on the clock"): a flight with logic steps of N/D, flown by a
script whose controls change between the game's steps, against the same
flight with the console's logic (the baseline), by --log player.

- With steps of 1 the game is the console's: the same lines.
- With shorter steps the aircraft at each game step stays within bounds
  of the console's logic's for the same controls: its attitude's angles
  within ANGLE, its speed within SPEED of it, its place within PLACE game
  steps of its flight. The console's step takes the controls it reads at
  its end for the whole step; here each logic step takes them for its own
  time, so a change of the controls within a game step gives that step
  part of the turn, the gain of speed and the move of each: the two differ
  by at most what a game step of the controls makes, for each change.
  Game steps in which the controls did not change are the game's own
  (said at the quit: most of them are).
- The controls are read each logic step: the game sees a change of them
  within a logic step of the time the script's line reaches it (a game
  step after the line's own, at any step length).
- The aircraft and the camera move every logic step, from the logic: each
  frame draws the aircraft at the time the logic has come to (not a game
  step behind), moved from the frame before by the logic step's share of
  the game step's flight, and turned by its share of the turn; neither
  stands a frame and then moves a game step's way at once. The camera, in
  the cockpit, is where the aircraft is; behind it and turned by the look
  it moves no further in a frame than the aircraft and the turn take it,
  but for the cuts of its view.
- The latency is printed: from a push of the stick at rest (the time the
  script's line reaches the game) to the end of the first logic step whose frame shows the
  aircraft answer, here and with the console's logic.

tests/CMakeLists.txt, the player tests.

    tests/player.py N/D SCRIPT WORK

N/D "display": the display's steps (--logic-dt display:...), each frame's
its own length; the bounds of steps shorter than the game's, a step up to
a game step long where a logic step's length counts.
"""

import math
import os
import re
import sys
from fractions import Fraction

import release_rates

STEP = re.compile(r"player: frame (\d+): place (-?\d+) (-?\d+) (-?\d+) angles (-?\d+) (-?\d+) (-?\d+) "
                  r"speed (-?\d+) rates (-?\d+) (-?\d+) (-?\d+)")
DRAWN = re.compile(r"player: drawn ([\d.]+) logic ([\d.]+) (clock|poses): place ([-\d.]+) ([-\d.]+) ([-\d.]+) "
                   r"turn ([-\d.]+) ([-\d.]+) ([-\d.]+) camera (-?\d+) (-?\d+) (-?\d+) "
                   r"forward (-?\d+) (-?\d+) (-?\d+) ms ([\d.]+)")
INPUT = re.compile(r"player: input logic ([\d.]+) ms ([\d.]+): held ([0-9a-f]+) axes (-?\d+) (-?\d+) (-?\d+) (-?\d+)")
COUNTS = re.compile(r"the player's aircraft on the clock: (\d+) shares of a game step, (\d+) frames drawn from "
                    r"them; game steps the game's own (\d+), summed over a change of the controls (\d+), left "
                    r"to the game's step (\d+)")
STATE = re.compile(r"state: frame (\d+): ([0-9a-f]{8})")
PAD = re.compile(r"^([\d.]+)\s+pad\s+(\w+)\s+([-\d.]+)", re.M)

ANGLE = 64     # angle units (4096 a turn): 5.6 degrees
SPEED = 0.02   # of the speed
PLACE = 12.0   # game steps of the flight
STEP_MS = 1000 / 30  # a game step; main sets it from the release (tests/release_rates.py)
# A script's line reaches the game a game step after its time, at any step
# length (src/game/develop.c, alphaville_develop_pad): the time the stick
# is pushed, for the game.
PIPE_MS = STEP_MS


def turn(a, b):
    """From angle a to b, the short way."""
    return (b - a + 2048) % 4096 - 2048


def steps(text):
    return {int(m.group(1)): tuple(int(x) for x in m.groups()[1:]) for m in STEP.finditer(text)}


def frames(text):
    return [(float(m.group(1)), float(m.group(2)), m.group(3), tuple(float(x) for x in m.groups()[3:6]),
             tuple(float(x) for x in m.groups()[6:9]), tuple(int(x) for x in m.groups()[9:12]),
             tuple(int(x) for x in m.groups()[12:15]), float(m.group(16))) for m in DRAWN.finditer(text)]


def pushes(script):
    """The script's times (ms) for the left stick pushed sideways from
    rest, with the stick's other axis at rest too."""
    at = {"leftx": 0.0, "lefty": 0.0}
    out = []
    for m in PAD.finditer(script):
        t, name, v = float(m.group(1)) * 1000 + PIPE_MS, m.group(2), float(m.group(3))
        if name == "leftx" and at["leftx"] == 0 and at["lefty"] == 0 and abs(v) >= 0.7:
            out.append(t)
        if name in at:
            at[name] = v
    return out


def latency(drawn, times, dt):
    """For each push, the ms from it to the end of the logic step of the
    first frame whose roll moves otherwise than in the frames before. (A
    push the game does not answer at once, the stick held while the
    aircraft levels off, is left out.) dt None: the display's steps, each
    frame's its own (the logic's time it shows less the frame before's)."""
    out = []
    length = {}
    for a, b in zip(drawn, drawn[1:]):
        length[id(b)] = b[1] - a[1]
    for t in times:
        before = [f for f in drawn if f[7] <= t]
        after = [f for f in drawn if f[7] > t - 2 * STEP_MS]
        if len(before) < 3 or not after:
            continue
        a, b = before[-2], before[-1]
        rate = turn(a[4][2], b[4][2]) / max(b[0] - a[0], 1e-6)  # a game step
        last = b
        for f in after:
            if f[0] <= b[0]:
                continue
            h = f[0] - last[0]
            if h > 0 and abs(turn(last[4][2], f[4][2]) / h - rate) > 2.0:
                # the frame is shown when its logic step ends
                h = float(dt) if dt is not None else length.get(id(f), 0)
                if f[7] + h * STEP_MS - t < 200:
                    out.append(f[7] + h * STEP_MS - t)
                break
            last = f
    return out


def bounds(run, console):
    """The player's aircraft at the game's steps of a run against the
    console's logic's: a line that says how far, and the failures."""
    failures = []
    angle = speed = place = rate = 0.0
    first = None
    common = sorted(set(run) & set(console))
    for f in common:
        a, b = run[f], console[f]
        if a != b and first is None:
            first = f
        angle = max(angle, max(abs(turn(a[i], b[i])) for i in (3, 4, 5)))
        speed = max(speed, abs(a[6] - b[6]) / max(b[6], 1))
        rate = max(rate, max(abs(a[i] - b[i]) for i in (7, 8, 9)))
        if f - 1 in console:
            flight = math.dist(console[f - 1][:3], b[:3]) or 1.0
            place = max(place, math.dist(a[:3], b[:3]) / flight)
    if len(common) < 100 or len(common) < len(console) - 3:
        failures.append(f"{len(common)} of the console's {len(console)} game steps in the run (--log player)")
    if angle > ANGLE:
        failures.append(f"the attitude {angle:.0f} angle units from the console's logic's, more than {ANGLE}")
    if speed > SPEED:
        failures.append(f"the speed {speed:.2%} from the console's logic's, more than {SPEED:.0%}")
    if place > PLACE:
        failures.append(f"the place {place:.2f} game steps of flight from the console's logic's, more than {PLACE}")
    return (f"at {len(common)} game steps, from the console's logic's at most: attitude {angle:.0f} angle "
            f"units, speed {speed:.2%}, place {place:.2f} game steps of flight, a control rate {rate:.0f}; "
            f"the same up to step {first}"), failures


def main():
    display = sys.argv[1] == "display"
    # the display's steps: each its own length, none longer than a game step
    dt, script, work = Fraction(1, 2) if display else Fraction(sys.argv[1]), sys.argv[2], sys.argv[3]
    longest = Fraction(1) if display else dt
    text = open(os.path.join(work, "output.txt"), errors="replace").read()
    base = open(os.path.join(work, "baseline.txt"), errors="replace").read()
    global STEP_MS, PIPE_MS
    STEP_MS = PIPE_MS = 1000 / release_rates.steps(text)
    failures = []

    run, console = steps(text), steps(base)
    if len(console) < 400:
        failures.append(f"{len(console)} game steps of the player logged, too few (--log player)")
    if dt >= 1:
        if STATE.findall(text) != STATE.findall(base) or run != console:
            failures.append("the game differs from the console's logic's with steps of 1")
    counts = COUNTS.search(text)
    if not counts:
        failures.append("no count of the player's shares at the quit")
        counts = [0] * 5
    else:
        counts = [int(x) for x in counts.groups()]

    line, bound_failures = bounds(run, console)
    print("player: " + line)
    failures += bound_failures
    first = next((f for f in sorted(set(run) & set(console)) if run[f] != console[f]), None)

    drawn = frames(text)
    if dt < 1:
        # Shared among the logic steps.
        shares, placed, same, summed, left = counts
        if summed < 5:
            failures.append(f"{summed} game steps summed over a change of the controls: the script's changes "
                            f"did not fall between the game's steps")
        if same < 5 * (summed + left):
            failures.append(f"{same} game steps the game's own against {summed + left} others")
        if first is None:
            failures.append("the game is the console's all through: the controls were not taken between its steps")
        print(f"player: {shares} shares, {placed} frames drawn from them; game steps the game's own {same}, "
              f"summed {summed}, left to the game's step {left}")

        # The controls are read each logic step.
        reads = [float(m.group(2)) for m in INPUT.finditer(text)]
        # (the sticks' lines: a button's may be held back from the game, the
        # hold for the target view)
        lines = sorted({float(m.group(1)) * 1000 + PIPE_MS for m in PAD.finditer(open(script).read())
                        if m.group(2) in ("leftx", "lefty")})
        late = 0.0
        for t in lines:
            after = [r for r in reads if r >= t - 1e-6]
            if after and after[0] - t < 3 * STEP_MS:
                late = max(late, after[0] - t)
        if late > float(longest) * STEP_MS + 0.5:
            failures.append(f"a change of the controls read {late:.1f} ms after the script's time, more than a "
                            f"logic step ({float(longest) * STEP_MS:.1f} ms)")
        print(f"player: {len(reads)} changes of the controls read, at most {late:.1f} ms after the script's time")

        # Every logic step moves the aircraft, from the logic.
        clock = [f for f in drawn if f[2] == "clock"]
        if len(clock) < 0.95 * len(drawn) or len(clock) < 400 / float(dt):
            failures.append(f"{len(clock)} of {len(drawn)} frames drew the aircraft as the logic has it")
        behind = max((abs(f[0] - f[1]) for f in clock), default=0)
        if behind > 1e-3:
            failures.append(f"a frame drew the aircraft {behind:.3f} game steps from the logic's time")
        uneven, jumps, cuts, turned, most = [], [], 0, [], 0.0
        for a, b in zip(clock, clock[1:]):
            h = b[0] - a[0]
            whole = int(math.floor(b[0] - 1e-9))
            if h <= 0 or h > float(longest) + 1e-3 or whole not in run or whole + 1 not in run:
                continue
            flight = math.dist(run[whole][:3], run[whole + 1][:3])
            moved = math.dist(a[3], b[3])
            most = max(most, moved / flight if flight else 0)
            # the share of the game step's flight, give or take a tenth of
            # it (the velocity changes with the controls)
            if flight and abs(moved - h * flight) > 0.1 * h * flight + 64:
                uneven.append((b[0], moved / flight, h))
            way = max(abs(turn(run[whole][i], run[whole + 1][i])) for i in (3, 4, 5))
            did = max(abs(turn(a[4][i], b[4][i])) for i in range(3))
            if did > h * way + 0.25 * way + 2:
                turned.append((b[0], did, way))
            cam = math.dist(a[5], b[5])
            if cam > 3 * h * flight + 0x8000:
                cuts += 1
                jumps.append((b[0], cam / flight))
        if uneven:
            failures.append(f"{len(uneven)} frames moved the aircraft otherwise than by the logic step's share "
                            f"of the game step's flight, the first {uneven[0]}")
        if turned:
            failures.append(f"{len(turned)} frames turned the aircraft further than the logic step's share of "
                            f"the game step's turn, the first {turned[0]}")
        if cuts > 6:
            failures.append(f"the camera jumped in {cuts} frames, the first {jumps[0]}")
        print(f"player: {len(clock)} frames drew the aircraft at the logic's time, each moved by the logic "
              f"step's share ({most:.3f} of a game step's flight at most); the camera cut {cuts} times")

    # The latency.
    times = pushes(open(script).read())
    here = latency(drawn, times, None if display else dt)
    there = latency(frames(base), times, Fraction(1))
    if len(here) < 3 or len(there) < 3:
        failures.append(f"the answers to {len(here)} and {len(there)} pushes of the stick found, too few")
    else:
        mean, base_mean = sum(here) / len(here), sum(there) / len(there)
        how = "the display's steps" if display else f"logic steps of {dt} ({1000 / STEP_MS / float(dt):.0f} a second)"
        print(f"player: latency, from a push of the stick to the frame that shows the aircraft answer: "
              f"{mean:.1f} ms ({min(here):.1f} to {max(here):.1f}) with {how}; {base_mean:.1f} ms "
              f"({min(there):.1f} to {max(there):.1f}) with the console's logic ({1000 / STEP_MS:.0f} a second); {len(here)} pushes")
        if display and mean > base_mean / 2:
            failures.append("the latency is not the shorter for the display's steps")
        if dt < 1 and not display and mean > base_mean * float(dt) + STEP_MS / 2:
            failures.append("the latency is not the shorter for the shorter steps")

    for f in failures:
        print("player: " + f)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

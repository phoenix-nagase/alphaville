#!/usr/bin/env python3
"""Checks framerate=deltatime on the displays a player may have (docs/refresh-rate.md,
"The setting"; docs/architecture.md, "The display's own steps"): a flight
with a development build's frame times (--logic-dt display:R[:KIND]),
the scripts' lines at the game's steps (--pad-steps), against the same
flight with the console's logic (the baseline, the displays-console
test's run, shared by all), by --log state,camera,clock,others,display.

- The logic's rules (tests/logic.py display): the same game at every game
  step, the clocks within a game step of the console's, the steps adding
  up to the game's, a frame for each logic step, each game step in a call
  of the game's frame of its own, steps from a 32nd of a game step to one.
- The frames at the logic's time and smooth (tests/others.py with the
  display's steps): every frame shows the logic's time; from one frame to
  the next the camera, the player's aircraft and each other actor move by
  no more than about their share of a game step's move, the share each
  frame's own; nothing stands and catches up; at the whole times where
  the game's step put them.
- The clock: each frame's logic time is the last frame's plus the step
  its frame time made (--log display), so the clock never goes back and
  no time is skipped (but at most FIRST of the calls' first steps that
  end at a whole time); none longer than a game step.
- What the display did is what the run was given (KIND): steady, every
  frame on time (but the first, a wait); vrr, most measured; free,
  frames the shortest and measured, none on time; slow, every frame
  capped at a game step, the game slower; stall, a wait for each stall
  longer than four game steps and a capped step for a shorter one;
  switch, the display's rate changed and the frames on time at each.

tests/CMakeLists.txt, the displays tests; tools/displays.py runs them all.

    tests/displays.py KIND BASELINE WORK

KIND is steady, vrr, free, slow, stall, switch or jitter; BASELINE the
console's logic's output; WORK the run's folder (its output.txt).
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import logic  # noqa: E402
import others  # noqa: E402

DISPLAY = re.compile(r"display: frame ([\d.]+) ms at (\d+) a second: ([\w ]+), a step of (\d+)/(\d+)")
FRAME = re.compile(r"others: frame (\d+) logic ([\d.]+) ")
FIRST = 3      # calls' first steps cut short at a whole time (the flight's first, the pause's end)
NEAR = 2e-4    # of a game step: the logic's time is printed to 4 places
KINDS = ("steady", "vrr", "free", "slow", "stall", "switch", "jitter")


def clock(text):
    """The frames' logic times against the steps their frame times made:
    (failures, frames, steps cut, the kinds of frame counted, the rates)."""
    failures = []
    step, last, cut, frames = None, None, 0, 0
    kinds, rates = {}, set()
    for m in re.finditer(f"{DISPLAY.pattern}|{FRAME.pattern}", text):
        if m.group(1) is not None:
            step = int(m.group(4)) / int(m.group(5))
            kinds[m.group(3)] = kinds.get(m.group(3), 0) + 1
            rates.add(int(m.group(2)))
            if step > 1:
                failures.append(f"a frame of {m.group(1)} ms made a step of {step:.4f} game steps, more than one")
            continue
        t = float(m.group(7))
        if last is not None and step is not None:
            frames += 1
            if t < last - NEAR:
                failures.append(f"the logic's time went back from {last} to {t}")
            elif abs(t - last - step) > NEAR:
                # a call's first step that would complete no game step
                # ends at the next whole time (docs/architecture.md, the gate)
                if abs(t - round(t)) < NEAR and last < t < last + step:
                    cut += 1
                else:
                    failures.append(f"the logic went from {last} to {t}, not by its step of {step:.4f}")
        last = t
    if cut > FIRST:
        failures.append(f"{cut} steps cut short at a whole time, more than {FIRST}")
    if frames < 300:
        failures.append(f"{frames} frames with their steps, too few (--log display,others)")
    return failures[:5], frames, cut, kinds, rates


def what_it_did(kind, kinds, rates):
    """Whether the frames were taken as the display given does them."""
    n = sum(kinds.values())
    on, measured = kinds.get("on time", 0), kinds.get("measured", 0)
    waits, capped, shortest = kinds.get("a wait", 0), kinds.get("capped", 0), kinds.get("the shortest", 0)
    ok = {
        "steady": on >= n - 1 and len(rates) == 1,
        "vrr": measured > n / 2 and capped == 0,
        "free": shortest > n / 10 and measured > n / 2 and on < n / 4,
        "slow": capped >= n - 1,
        "stall": waits >= 2 and capped >= 1 and on > 0.95 * n,
        "switch": len(rates) > 1 and on >= n - 2 * len(rates),
        "jitter": on > n / 2 and measured and capped and shortest and waits,
    }[kind]
    return [] if ok else [f"the frames were taken as {kinds} at {sorted(rates)} a second, not as a {kind} display's"]


def main():
    kind, baseline, work = sys.argv[1:4]
    if kind not in KINDS:
        print(f"displays: KIND is one of {', '.join(KINDS)}")
        return 1
    text = open(os.path.join(work, "output.txt"), errors="replace").read()
    base = open(baseline, errors="replace").read()

    failures = logic.check(text, base, None, True) or []
    failures += others.check(None, text, base, say=print, display=True)[0]
    clock_failures, frames, cut, kinds, rates = clock(text)
    failures += clock_failures
    failures += what_it_did(kind, kinds, rates)
    print(f"displays: {kind} at {', '.join(map(str, sorted(rates)))} a second: {frames} frames each at the last's "
          f"logic time plus its step ({cut} cut short at a whole time); taken as "
          + ", ".join(f"{k} {v}" for k, v in kinds.items()))
    for f in failures:
        print("displays: " + f)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

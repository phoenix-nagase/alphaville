#!/usr/bin/env python3
"""Checks what the clock runs (docs/architecture.md, "What the clock
runs"): a flight with logic steps of N/D, or with frames drawn between the
game's steps (--draws), against the same flight with the console's logic
(the baseline), by what each did at a time (--log events).

- The same things are done, in the same order: the player's track logged,
  the radio's messages and the banners taken, the holds of a message's and
  an alarm's priority run out, an alarm's second sound.
- Each within one logic step of its time in the 30 a second game (at the
  same time when the steps are the game's).
- By the clock: with steps shorter than the game's the track is logged by
  the port's code at the time the clock opened ("clock"), never by the
  game's step; nothing is done by a frame between but the sounds it is
  kept from starting again ("sound-again").

tests/CMakeLists.txt, the events tests.

    tests/events.py N/D WORK
"""

import os
import re
import sys
from collections import Counter
from fractions import Fraction

EVENT = re.compile(r"event: ([\w-]+) (-?\d+): (\w+) time ([\d.]+) dt (\d+)/(\d+)")
# at least so many of each in the baseline, for the test to tell
WANT = {"track": 3, "message": 3, "message-hold": 3}


def events(text):
    return [(m.group(1), int(m.group(2)), m.group(3), float(m.group(4)))
            for m in EVENT.finditer(text)]


def main():
    dt, work = Fraction(sys.argv[1]), sys.argv[2]
    run = events(open(os.path.join(work, "output.txt"), errors="replace").read())
    base = events(open(os.path.join(work, "baseline.txt"), errors="replace").read())
    failures = []

    again = [e for e in run if e[0] == "sound-again"]
    run = [e for e in run if e[0] != "sound-again"]
    count = Counter(e[0] for e in base)
    for name, least in WANT.items():
        if count[name] < least:
            failures.append(f"{count[name]} of {name} with the console's logic, too few to tell (--log events)")
    if any(e[0] == "sound-again" or e[2] in ("between", "clock") for e in base):
        failures.append("the console's logic did something between its steps or by the clock")

    late = 0.0
    if [e[:2] for e in run] != [e[:2] for e in base]:
        k = next((i for i, (a, b) in enumerate(zip(run, base)) if a[:2] != b[:2]), min(len(run), len(base)))
        failures.append(f"what was done differs from the console's logic's, from event {k} of {len(base)} on: "
                        f"{run[k:k + 1]} against {base[k:k + 1]}")
    else:
        allowed = float(dt) + 0.001 if dt != 1 else 0.0
        for e, b in zip(run, base):
            late = max(late, abs(e[3] - b[3]))
            if abs(e[3] - b[3]) > allowed:
                failures.append(f"{e[0]} {e[1]} at the time {e[3]}, {b[3]} with the console's logic: more than "
                                f"a logic step ({float(dt):.3f}) apart")
                break
    between = [e for e in run if e[2] == "between"]
    if between:
        failures.append(f"{len(between)} done by a frame between, the first {between[0]}")
    if dt < 1:
        stepped = [e for e in run if e[0] == "track" and e[2] != "clock"]
        if stepped:
            failures.append(f"{len(stepped)} of the track's places logged by the game's step, not by the clock: "
                            f"{stepped[0]}")

    print(f"events: {len(run)} done as with the console's logic ({dict(count)}), at most {late:.3f} game steps "
          f"from its times; {len(again)} sounds not started again by a frame between")
    for f in failures:
        print("events: " + f)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

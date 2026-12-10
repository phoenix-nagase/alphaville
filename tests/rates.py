#!/usr/bin/env python3
"""Checks a mission's flight at a rate (docs/testing.md, "Every mission at
every rate"): the flight with logic steps of N/D, the scripts' lines at the
game's steps (--pad-steps), against the same flight with the console's
logic (the baseline), by tests/others.py and tests/fine.py together:

- the gate: the game's state (--log state), the camera, the player's
  aircraft and every other actor at each game step (--log others) and the
  things stepped in finer units at each (--trace-fine) are the console's
  logic's;
- every frame placed shows the logic's time, and nothing drawn (the
  camera, the player's aircraft, the other actors) moves further from a
  frame to the next than the logic step's share of a game step's move;
- the rounds, the missiles, the debris, the smoke and the explosions move
  in every logic step by its share of their amounts and arrive where the
  game's step puts them; the other actors within the bounds the others
  and fine tests hold them to, a place at a whole time within what its
  step's move changed by (tests/others.py; the units of missions 11 and
  27 that rise or speed up by their scripts).

A mission's flight need not have many of each (fine.py's fewest are not
asked for here): the flight is whatever the first seconds of that mission
are, the gun held and a missile fired every one and a half seconds.

tests/CMakeLists.txt, the rates tests; tools/rates.py runs every mission
at every rate and prints the table of docs/testing.md.

    tests/rates.py N/D WORK
"""

import os
import sys
from fractions import Fraction

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fine  # noqa: E402
import others  # noqa: E402


def check(dt, work, say=print):
    """The failures of the run in work, and what was measured: others' and
    fine's."""
    def read(name):
        return open(os.path.join(work, name), errors="replace").read()

    output = read("output.txt")
    failures, measured = others.check(dt, output, read("baseline.txt"), say=say)
    more, fine_measured = fine.check(dt, read("fine.txt"), read("fine-baseline.txt"), output, fewest={}, say=say)
    # the other actors' places at the whole times are others' to bound, by
    # the change of each one's step's move
    failures += [f for f in more if "arrivals of an actor's place" not in f]
    measured["fine"] = fine_measured
    return failures, measured


def main():
    dt, work = Fraction(sys.argv[1]), sys.argv[-1]
    failures, _ = check(dt, work)
    for f in failures:
        print("rates: " + f)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

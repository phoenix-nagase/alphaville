#!/usr/bin/env python3
"""Checks that the game's actors fly where the console's do (--log others):
mission 10's formation, a leader and three wingmen flying to a point near
the ceiling, at four steps of a flight with nobody at the keys, against
the places PCSX-Redux printed for the console's (each coordinate the
position over 4096, toward zero). Their steering is libgte's math on
whole numbers (catan, the RotMatrix family, RotTrans, ratan2), so every
unit of it is the console's or the formation drifts and climbs: with
PsyCross's own sine table and arctangent it was past -28000 by 70
seconds, where the console's levels off near -17500.

The close enemy (actor 2) is the console's up to step 105, where it takes
the player as its target and its speed reads the record's heading
difference before anything has written it: on the console what was in
that memory before, in the port 0 (docs/architecture.md, "Memory the game
reads before writing").

tests/CMakeLists.txt, the console-paths tests.

    tests/console_paths.py WORK
"""

import os
import re
import sys

# step: actor: (x, y, z), from the console
CONSOLE = {
    150: {3: (-184926, -17114, -184274), 4: (-184217, -17114, -184984),
          5: (-184247, -17614, -184378), 6: (-198194, -17114, -198300)},
    300: {3: (-174911, -17376, -174378), 4: (-174214, -17376, -175075),
          5: (-174279, -17876, -174433), 6: (-188246, -17376, -188336)},
    450: {3: (-164983, -17468, -164384), 4: (-164304, -17468, -165064),
          5: (-164304, -17968, -164489), 6: (-178284, -17468, -178378)},
    600: {3: (-155024, -17515, -154423), 4: (-154359, -17515, -155088),
          5: (-154374, -18015, -154498), 6: (-168369, -17515, -168373)},
}


def main():
    work = sys.argv[1]
    seen = {}
    for line in open(os.path.join(work, "output.txt"), errors="replace"):
        m = re.match(r"alphaville: others: step (\d+) .*?actors ?(.*)$", line)
        if not m or int(m.group(1)) not in CONSOLE:
            continue
        actors = {}
        for a in m.group(2).split():
            k, v = a.split(":")
            actors[int(k)] = tuple(int(int(c) / 4096) for c in v.split(",")[:3])
        seen[int(m.group(1))] = actors
    bad = 0
    for step, want in sorted(CONSOLE.items()):
        got = seen.get(step)
        if got is None:
            print(f"step {step}: not in the log")
            bad += 1
            continue
        for k, place in sorted(want.items()):
            ok = got.get(k) == place
            print(f"step {step} actor {k}: {got.get(k)}" + ("" if ok else f", the console's {place}"))
            bad += not ok
    if bad:
        sys.exit(1)


if __name__ == "__main__":
    main()

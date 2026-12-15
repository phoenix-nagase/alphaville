#!/usr/bin/env python3
"""Checks that the port's game is the console's, step by step: a mission's
flight with a recorded controller (--movie), traced (--log trace), against
the trace of the console's own game an emulator (PCSX-Redux) recorded with
the same controller from the same code point (tests/console/NAME.txt;
docs/release.md, "The console's game: a trace and a movie").

A reference keeps the console's `start` line, the `init` words of its
records that the flight reads before writing (the menus' leftovers), and
its controller's records where they change (the movie the run plays,
which sets those), and the `state`, `actor` and `tgt` lines at some steps. Each of those lines must be in the run's
log, word for word. Where they are not, it says for each actor the first
step it differs and how, in the order they went apart: the first is
where to look.

A difference known and explained is a comment line of the reference,

    # known: KEY from STEP: why

and that key's lines from that step on are not held to the console's.

tests/CMakeLists.txt, the console-N tests.

    tests/console_traces.py REFERENCE WORK
"""

import os
import re
import sys

LINE = re.compile(r"trace: (\d+) ((?!pad|init)[a-z]\w*) (.*)$")


def lines(path):
    out = {}
    for line in open(path, errors="replace"):
        m = LINE.search(line.rstrip())
        if m:
            out[(int(m.group(1)), m.group(2))] = m.group(3)
    return out


def main():
    reference, work = sys.argv[1], sys.argv[2]
    want = lines(reference)
    known = {}
    for line in open(reference, errors="replace"):
        m = re.match(r"# known: (\S+) from (\d+): (.*)", line)
        if m:
            known[m.group(1)] = (int(m.group(2)), m.group(3).strip())
            print(f"known: {m.group(1)} from step {m.group(2)}: {m.group(3).strip()}")
    want = {k: v for k, v in want.items() if not (k[1] in known and k[0] >= known[k[1]][0])}
    got = lines(os.path.join(work, "output.txt"))
    steps = sorted({s for s, _ in want})
    missing = [k for k in want if k not in got]
    first = {}
    for k in sorted(want):
        if k in got and got[k] != want[k] and k[1] not in first:
            a, b = want[k].split(), got[k].split()
            first[k[1]] = (k[0], [(x, y) for x, y in zip(a, b) if x != y])
    print(f"{len(want)} lines of the console's at {len(steps)} steps ({steps[0]} to {steps[-1]}): "
          f"{len(want) - len(missing) - sum(1 for k in want if k in got and got[k] != want[k])} the same, "
          f"{len(missing)} not in the run")
    for key, (step, words) in sorted(first.items(), key=lambda t: (t[1][0], t[0])):
        print(f"  step {step} {key}: " + ", ".join(f"{x} (the console's) / {y}" for x, y in words))
    if missing:
        print("  not in the run: " + ", ".join(f"step {s} {k}" for s, k in sorted(missing)[:10]))
    sys.exit(1 if first or missing else 0)


if __name__ == "__main__":
    main()

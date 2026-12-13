#!/usr/bin/env python3
"""Checks the retarget setting (src/game/config.c, src/game/replace/dat00/hud_targets.c).

Both tests fly mission 4 by tests/scripts/retarget.txt, shooting, with
--log state,target: the target log has a line for each change of the
player's target and each press of the target button, with why (next or
previous for a press; picked, gone, lost, gone,picked, lost,picked for the
game's own changes: docs/settings.md).

    tests/retarget.py auto WORK

The run with retarget=auto against one without the setting: the same game,
state for state, and the same changes of the target, among them the game
taking an off-screen target away (lost) and the press.

    tests/retarget.py manual WORK

The run with retarget=manual against one with auto: the same changes up to
where auto loses the target; from there the target stays the one it was,
none lost, until the scripted press, which changes it.
"""

import os
import re
import sys

LINE = re.compile(r"alphaville: target: frame (\d+) at [\d.]+ s: (-?\d+) to (-?\d+): ([\w,]+)$", re.M)

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def targets(text):
    return [(int(f), int(a), int(b), why) for f, a, b, why in LINE.findall(text)]


def states(text):
    return re.findall(r"state: frame \d+: \w+", text)


def said(changes):
    return "; ".join(f"{f}: {a} to {b} {why}" for f, a, b, why in changes)


def main():
    kind, work = sys.argv[1], sys.argv[2]
    out = open(os.path.join(work, "output.txt")).read()
    base = open(os.path.join(work, "baseline.txt")).read()
    run, other = targets(out), targets(base)
    print(f"{kind}: {said(run)}")
    print(f"baseline: {said(other)}")
    presses = [c for c in run if c[3] in ("next", "previous")]
    check(len(presses) == 1, f"the script's press of the target button logged ({len(presses)})")

    if kind == "auto":
        state = states(out)
        check(len(state) >= 40 and state == states(base),
              f"the game's state the same as without the setting ({len(state)} digests)")
        check(run == other, "the same changes of the target as without the setting")
        lost = [c for c in run if c[3].startswith("lost")]
        check(bool(lost and presses) and lost[0][0] < presses[0][0],
              "the game takes an off-screen target away before the press (lost)")
    else:
        lost = [c for c in other if c[3].startswith("lost")]
        check(bool(lost), "with auto the game takes an off-screen target away (lost)")
        check(not any(c[3].startswith("lost") for c in run), "with manual no target is taken away (lost)")
        if lost and presses:
            at, held = lost[0][0], lost[0][1]
            press = presses[0]
            check([c for c in run if c[0] < at] == [c for c in other if c[0] < at],
                  f"the same changes as with auto before frame {at}")
            between = [c for c in run if at <= c[0] < press[0]]
            check(not between, f"the target {held} kept from frame {at} to the press at {press[0]} ({said(between)})")
            check(press[1] == held and press[2] >= 0 and press[2] != held,
                  f"the press changes the target ({press[1]} to {press[2]})")

    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

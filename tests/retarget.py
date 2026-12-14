#!/usr/bin/env python3
"""Checks the retarget setting (src/game/config.c, src/game/replace/dat00/hud_targets.c).

The first three fly mission 4 by tests/scripts/retarget.txt in a 4:3
window, shooting, with --log state,target: the target log has a line for each change of the
player's target and each press of the target button, with why (next or
previous for a press; picked, gone, lost, gone,picked, lost,picked for the
game's own changes: docs/settings.md).

    tests/retarget.py original WORK
    tests/retarget.py auto WORK

The run with retarget=original against one without the setting, and with
auto against original (at 4:3 both are the game's): the same game, state
for state, and the same changes of the target, among them the game
taking an off-screen target away (lost) and the press.

    tests/retarget.py manual WORK

The run with retarget=manual against one with auto: the same changes up to
where auto loses the target; from there the target stays the one it was,
none lost, until the scripted press, which changes it.

    tests/retarget.py wide WORK

Mission 4's flight by tests/scripts/retarget-wide.txt in a 2560x1080
window, widescreen turned on at 13 seconds, against the same in a 4:3
window: the same game up to there; where 4:3 takes the target away as off
the screen, having had no box for the second before, the wide run had it
in the window's part past the console's screen, its box drawn there
(--log target's box lines), and keeps it. The wide run has retarget=auto.

    tests/retarget.py original-wide WORK

Mission 1's flight by tests/scripts/combat.txt in a 2560x1080 window
with retarget=original against the same with auto: where original takes
the target away as off the screen, having had no box for the second
before, auto had it boxed between the console's share of the window
(145/160 of the half-width and 105/120 of the half-height from the
middle) and the window's edges less 15 pixels, and keeps it.
"""

import os
import re
import sys

BOX = re.compile(r"alphaville: target box: frame (\d+): (-?\d+) (?:at (-?\d+) (-?\d+)|off)$", re.M)
LINE = re.compile(r"alphaville: target: frame (\d+) at [\d.]+ s: (-?\d+) to (-?\d+): ([\w,]+)$", re.M)

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def targets(text):
    return [(int(f), int(a), int(b), why) for f, a, b, why in LINE.findall(text)]


def boxes(text):
    """{frame: (target, (x, y) of its box's middle, or None)}"""
    return {int(f): (int(t), (int(x), int(y)) if x else None) for f, t, x, y in BOX.findall(text)}


def in_margins(at):
    """past the console's screen: the game's limits, 15 pixels in from 320 by 240"""
    return at is not None and not (15 < at[0] < 305 and 15 < at[1] < 225)


def view(text):
    """the flight's screen, left, right, top, bottom, in the console's pixels"""
    m = re.findall(r"view: program \d+ mode 4 display \S+ margins (\d+) rows (\d+)", text)
    cols, rows = (int(v) for v in m[-1]) if m else (0, 0)
    return -cols, 320 + cols, -rows, 240 + rows


def in_original(at, screen):
    """within retarget=original's limits: the console's share of the screen"""
    l, r, t, b = screen
    return abs(2 * at[0] - (l + r)) * 160 < (r - l) * 145 and abs(2 * at[1] - (t + b)) * 120 < (b - t) * 105


def in_auto(at, screen):
    """within retarget=auto's: 15 pixels in from the screen's edges"""
    l, r, t, b = screen
    return l + 15 < at[0] < r - 15 and t + 15 < at[1] < b - 15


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
    if kind not in ("wide", "original-wide"):
        check(len(presses) == 1, f"the script's press of the target button logged ({len(presses)})")

    if kind == "wide":
        margins = re.findall(r"view: program \d+ mode 4 display \S+ margins (\d+)", out)
        check(bool(margins) and int(margins[-1]) > 0, f"the wide run's flight has margins ({margins[-1:]})")
        before = [d for d in states(out) if int(d.split()[2].rstrip(":")) < 360]
        check(len(before) >= 8 and before == [d for d in states(base) if int(d.split()[2].rstrip(":")) < 360],
              f"the game's state the same in both runs before 13 seconds ({len(before)} digests)")
        lost = [c for c in other if c[3].startswith("lost")]
        check(bool(lost), "at 4:3 the game takes an off-screen target away (lost)")
        if lost:
            at, held = lost[0][0], lost[0][1]
            check([c for c in run if c[0] < at] == [c for c in other if c[0] < at],
                  f"the same changes as at 4:3 before frame {at}")
            wide, narrow = boxes(out), boxes(base)
            frames = range(at - 0x1F, at + 1)
            off = [f for f in frames if narrow.get(f) == (held, None)]
            check(len(off) >= 0x1E, f"at 4:3 target {held} had no box for the second before frame {at} ({len(off)} frames)")
            shown = [f for f in off if wide.get(f, (None,))[0] == held and in_margins(wide[f][1])]
            places = [wide[f][1] for f in shown]
            check(len(shown) >= 10,
                  f"the wide run has target {held} boxed past the console's screen then ({len(shown)} frames, "
                  f"{places[:1]} to {places[-1:]})")
            check(not [c for c in run if c[0] == at and c[1] == held],
                  f"the wide run keeps target {held} at frame {at}")

    elif kind == "original-wide":
        screen = view(out)
        check(screen == view(base) and screen[0] < 0, f"both runs' flight has margins ({screen})")
        lost = [c for c in run if c[3].startswith("lost")]
        check(bool(lost), "with original the game takes an off-screen target away (lost)")
        if lost:
            at, held = lost[0][0], lost[0][1]
            before = [d for d in states(out) if int(d.split()[2].rstrip(":")) < at]
            check(len(before) >= 8 and before == [d for d in states(base) if int(d.split()[2].rstrip(":")) < at],
                  f"the game's state the same in both runs before frame {at} ({len(before)} digests)")
            check([c for c in run if c[0] < at] == [c for c in other if c[0] < at],
                  f"the same changes as with auto before frame {at}")
            mine, theirs = boxes(out), boxes(base)
            frames = range(at - 0x1F, at + 1)
            off = [f for f in frames if mine.get(f) == (held, None)]
            check(len(off) >= 0x1E,
                  f"with original target {held} had no box for the second before frame {at} ({len(off)} frames)")
            band = [f for f in off if theirs.get(f, (None,))[0] == held and theirs[f][1] is not None
                    and in_auto(theirs[f][1], screen) and not in_original(theirs[f][1], screen)]
            places = [theirs[f][1] for f in band]
            check(len(band) >= 10,
                  f"auto has target {held} boxed past original's limits, within its own, then ({len(band)} frames, "
                  f"{places[:1]} to {places[-1:]})")
            check(not [c for c in other if c[0] == at and c[1] == held], f"auto keeps target {held} at frame {at}")

    elif kind in ("original", "auto"):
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

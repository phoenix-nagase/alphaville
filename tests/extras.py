#!/usr/bin/env python3
"""Checks the Extras (docs/extras.md; src/game/extras.h).

The extras-level-N tests: from the title's menu (--title), the settings
menu's level select, driven by its keys (tests/scripts/extras-level-N.txt),
starts mission N flown at once; the flight is won (--finish) and the title
comes again. The mission is said started and flies; the game's state
(--log state) is the one of the baseline's run, --mission N --fly, frame
for frame; the save has not reached the mission, so its progress, which
the flight changed, is put back at the title, and the save written there
(--save-title, as the FREE MISSION list's Save writes it) is the same file
as the one written before the flight, which is the file on disk.

The extras-free-16 test: the same with the save's progress as after the
campaign won in both line-ups (--unlock): mission 16 is reached, so the
start plays as FREE MISSION: nothing put back, the title opens at the
FREE MISSION list, and the save written there keeps the mission's records:
mission 16 cleared, its best time at the normal level.

The extras-viewer test: the settings menu's Model viewer opens the game's
MODEL DISPLAY, the script's controller shows a model, turns it with the
right stick and then the d-pad (drawn as meshes, vertices=native), shows
the file's next model, and goes back to the list and out of it: the
title's menu again.

    tests/extras.py level N WORK
    tests/extras.py free N WORK
    tests/extras.py viewer WORK
"""

import os
import re
import sys

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def read(path):
    with open(path, errors="replace") as f:
        return f.read()


STATE = re.compile(r"^alphaville: state: frame (\d+): ([0-9a-f]+)$", re.M)
SAVED = re.compile(r"the save written at the title: status (-?\d+), digest ([0-9a-f]+)")
RESTORED = re.compile(r"extras: the save's progress put back \((\d+) bytes changed\), digest ([0-9a-f]+)")

# The card's save file (src/platform/card.h), and how much of it the game writes:
# its SaveFile, the card header, the shared record, eight slots and the
# copies (Bellissima's include/structs.h).
SAVE_FILE = os.path.join("prefs", "card1", "BASLUS-00404ACECMBT2")
SAVE_SIZE = 0x200 + 0x360 + 8 * 0x21C + 0x360 + 0x21C


def fnv(data):
    h = 2166136261
    for b in data:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


# In the save file: the shared record's missions (a byte each: bit 0
# reached, bit 1 cleared) and best times (by level, then mission).
MISSIONS = 0x200
BEST_TIMES = 0x200 + 0x24


def save_mission(data, n):
    """Mission n's byte in the save, and its best time at the normal level."""
    flags = data[MISSIONS + n - 1]
    at = BEST_TIMES + (1 * 0x21 + n - 1) * 4
    return flags, int.from_bytes(data[at:at + 4], "little")


def level(n, work, free=False):
    out = read(os.path.join(work, "output.txt"))
    base = read(os.path.join(work, "baseline.txt"))

    started = re.search(r"extras: mission %d \(([^)]*)\), (\w+), (.*?), flown at once; (.*)" % n, out)
    check(started is not None, "the level select starts mission %d, flown at once" % n)
    if started:
        print("  %s" % started.group(0))
        if free:
            check("as FREE MISSION" in started.group(4), "the save has reached it: played as FREE MISSION")
        else:
            check("not reached" in started.group(4), "the save has not reached it: its progress put back at the title")
    check(("mission %d flies" % n) in out, "mission %d flies" % n)
    check(("mission %d ends as won" % n) in out, "its flight won")

    states = STATE.findall(out)
    base_states = STATE.findall(base)
    common = min(len(states), len(base_states))
    check(common >= 4, "the flight's states logged (%d, the baseline's %d)" % (len(states), len(base_states)))
    same = states[:common] == base_states[:common]
    check(same, "the game's state as --mission %d --fly's, frame for frame (%d states)" % (n, common))

    restored = RESTORED.findall(out)
    saved = SAVED.findall(out)
    check(len(saved) >= 2, "the save written at the title before the flight and after it (%d)" % len(saved))
    check(all(s[0] == "0" for s in saved), "every write done")
    if free:
        check(not restored, "nothing put back")
        check(len(saved) >= 2 and saved[0][1] != saved[-1][1], "the file after the flight another, with its records")
    else:
        check(len(restored) == 1, "the progress put back once, at the title")
        if restored:
            check(int(restored[0][0]) > 0, "the flight had changed the progress (%s bytes)" % restored[0][0])
        if len(saved) >= 2:
            check(saved[0][1] == saved[-1][1], "the same file after the flight (%s, %s)" % (saved[0][1], saved[-1][1]))
            order = out.find("the save written at the title", out.find("progress put back"))
            check(order >= 0, "the second write after the progress was put back")
    path = os.path.join(work, SAVE_FILE)
    if os.path.exists(path):
        data = open(path, "rb").read()
        digest = "%08x" % fnv(data[:SAVE_SIZE])
        check(bool(saved) and digest == saved[-1][1], "the file on disk is the one written (%s)" % digest)
        flags, best = save_mission(data, n)
        if free:
            check(flags & 3 == 3 and best > 0, "in it mission %d reached and cleared, its best time %d" % (n, best))
        else:
            check(flags & 3 == 0 and best == 0, "in it mission %d neither reached nor cleared, no best time" % n)
    else:
        check(False, "the save file %s written" % SAVE_FILE)


VIEWER = re.compile(r"extras: viewer (\w+)(?:: entry (\d+) \(([^)]*)\), model (\d+) of (\d+), turned (\d+) (\d+), "
                    r"distance (\d+), meshes (\d+))?")


def viewer(work):
    out = read(os.path.join(work, "output.txt"))
    said = [m for m in VIEWER.finditer(out)]
    whats = [m.group(1) for m in said]
    print("  " + ", ".join(whats))
    check(whats[:1] == ["opened"], "the viewer opened from the menu")
    models = [m for m in said if m.group(1) == "model"]
    check(len(models) == 2, "two models shown (%d)" % len(models))
    if models:
        first = models[0]
        check(first.group(3) == "A-4" and first.group(4) == "1" and int(first.group(5)) > 1,
              "the list's first entry, the A-4, its first model of %s" % first.group(5))
    turns = [m for m in said if m.group(1) == "turned"]
    check(len(turns) == 2, "turned twice (%d)" % len(turns))
    if models and len(turns) == 2:
        yaw0, pitch0 = int(models[0].group(6)), int(models[0].group(7))
        yaw1, pitch1 = int(turns[0].group(6)), int(turns[0].group(7))
        yaw2, pitch2 = int(turns[1].group(6)), int(turns[1].group(7))
        # the stick to the right turns as the d-pad's right does: the yaw
        # down, by up to 64 a frame
        turned = (yaw0 - yaw1) % 4096
        check(pitch1 == pitch0 and 0 < turned <= 64 * 60, "the right stick turned it about its height (%d)" % turned)
        down = (pitch1 - pitch2) % 4096
        check(yaw2 == yaw1 and 0 < down <= 32 * 30 + 32, "the d-pad turned it about its width (%d)" % down)
        check(models[1].group(4) == "2", "the next model shown")
        # vertices=native, the default: its faces given as meshes (none
        # yet when a model is said loaded, before its first frame)
        check(int(turns[0].group(9)) > 0 and int(turns[1].group(9)) > 0,
              "its faces drawn as meshes (%s, %s)" % (turns[0].group(9), turns[1].group(9)))
    check(whats[-1:] == ["closed"], "the viewer closed")
    after = out[out.rfind("extras: viewer closed"):]
    check("extras: at the title's menu" in after, "the title's menu again")


def main():
    args = sys.argv[1:]
    if len(args) == 3 and args[0] in ("level", "free"):
        level(int(args[1]), args[2], args[0] == "free")
    elif len(args) == 2 and args[0] == "viewer":
        viewer(args[1])
    else:
        print(__doc__)
        return 2
    if failures:
        print("%d failed" % len(failures))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

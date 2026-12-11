#!/usr/bin/env python3
"""Checks the menus at the display's rate (framerate=display,
docs/refresh-rate.md): the campaign's start played from the boot through
the title, the opening briefing, the hangar, mission 1's flight and its
debriefing, once with framerate=display on a display of RATE frames a
second (--menus-rate, under --fast) and once with framerate=console.
tests/CMakeLists.txt, the menus-rate tests.

From what a development build prints: each screen's view when it changes
(`view: ...`), the mission ends and results, and at the end the menus'
counts (`the menus at the display's rate: ...`).

- both: the same screens in the same order, the same mission ends and the
  same results: the game is the same; and as many of the menus' updates;
- framerate=console: every frame of the menus the game's own, nothing
  kept, drawn again or drawn between: the console's picture;
- framerate=display: RATE / 60 frames shown for each of the game's, less
  one at most at each screen's change; every scene of the menus but the
  first kept and drawn again; at least 95 in 100 of their primitives found
  in the scene before.

    tests/menus_rate.py RATE WORK

With `motion` for RATE, the motion trace of RATE 120's frames (WORK's
motion.txt) and of the console's over the same time (baseline-motion.txt)
are compared, by tools/motion.py: nine in ten of the corners drawn
between bend by BETWEEN_LIMIT or less, as the motion between two of the
game's frames is even; at the updates' frames, nine in ten bend no more
than the console's do (their own steps' unevenness, halved).
"""

import os
import re
import sys

VIEW = re.compile(r"view: program (\d+) mode (-?\d+) display (\d+)x(\d+) margins (\d+) rows (\d+) menus (\d)")
COUNTS = re.compile(r"the menus at the display's rate: (\d+) frames shown for (\d+) of the game's, (\d+) of "
                    r"them between, (\d+) waits drawing none; scenes kept (\d+), not drawn again (\d+), "
                    r"drawn again (\d+), cuts (\d+); primitives (\d+), found in the scene before (\d+); "
                    r"frames between drawn (\d+)")
GAME = re.compile(r"(mission \d+ (?:flies|ends as \w+)|results: .*)")
NAMES = ("frames", "updates", "between", "waited", "kept", "undrawable", "drawn", "cuts", "prims", "found",
         "drawn_between")

BETWEEN_LIMIT = 0.05  # in the console's pixels

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def read(path):
    out = open(path).read()
    views = [tuple(int(v) for v in m) for m in VIEW.findall(out)]
    counts = COUNTS.search(out)
    if not views or not counts:
        sys.exit("menus_rate: no view lines or counts in " + path)
    game = [re.sub(r"^\S+ s: ", "", g) for g in GAME.findall(out)]
    return views, dict(zip(NAMES, (int(c) for c in counts.groups()))), game


def counts(rate, work):
    shown, d, game = read(os.path.join(work, "output.txt"))
    base, c, base_game = read(os.path.join(work, "baseline.txt"))
    changes = len(shown)

    check(shown == base, f"the same {len(shown)} screens in the same order")
    check(game == base_game and any("results" in g for g in game),
          f"the same {len(game)} mission ends and results")
    check(d["updates"] == c["updates"] and d["updates"] > 1000,
          f"as many of the menus' updates: {d['updates']}, the console's {c['updates']}")

    check(c["frames"] == c["updates"] and c["between"] == 0 and c["kept"] == 0 and c["drawn_between"] == 0,
          f"framerate=console: {c['frames']} frames for {c['updates']} updates, none between, none kept")

    want = d["updates"] * rate // 60
    check(want - changes <= d["frames"] <= want + 1,
          f"framerate=display: {d['frames']} frames for {d['updates']} updates, {want} at {rate} a second")
    check(d["between"] == d["drawn_between"] == d["frames"] - d["updates"],
          f"{d['between']} of them between")
    check(d["kept"] >= d["updates"] - 1 and d["drawn"] + d["undrawable"] == d["kept"] and d["undrawable"] <= 2,
          f"{d['kept']} scenes kept, {d['drawn']} drawn again, {d['undrawable']} not")
    check(d["found"] * 100 >= d["prims"] * 95,
          f"{d['found']} of {d['prims']} primitives found in the scene before")


def motion_check(work):
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
    import motion  # noqa: E402

    shown, _ = motion.analyse(os.path.join(work, "motion.txt"))
    base, _ = motion.analyse(os.path.join(work, "baseline-motion.txt"))

    def bends(out, sort):
        got = []
        flips = 0
        for (kind, s), r in out.items():
            if s == sort:
                got += [b for b, _ in r["bends"]]
                flips += r["flips"]
        return sorted(got), flips

    between, between_flips = bends(shown, "menu between share")
    update, update_flips = bends(shown, "menu update share")
    console, console_flips = bends(base, "menu update share")
    for name, got in (("between", between), ("updates'", update), ("console's", console)):
        if len(got) < 10000:
            check(False, f"the {name} frames: {len(got)} corners followed, too few")
            return
    p90 = motion.percentile(between, 0.9)
    check(p90 <= BETWEEN_LIMIT, f"the frames between: {len(between)} corners, nine in ten bend {p90:.3f} or less")
    u90, c90 = motion.percentile(update, 0.9), motion.percentile(console, 0.9)
    check(u90 <= c90, f"the updates' frames: nine in ten bend {u90:.2f} or less, the console's {c90:.2f}")
    check(between_flips + update_flips <= 2 * console_flips,
          f"textures in perspective and out: {between_flips + update_flips}, the console's {console_flips}")


def main():
    what, work = sys.argv[1], sys.argv[2]
    if what == "motion":
        motion_check(work)
    else:
        counts(int(what), work)
    if failures:
        sys.exit("menus_rate: %d failed" % len(failures))


if __name__ == "__main__":
    main()

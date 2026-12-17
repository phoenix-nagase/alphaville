#!/usr/bin/env python3
"""Checks the menus at the display's rate (framerate=interpolation,
docs/refresh-rate.md): the campaign's start played from the boot through
the title, skipping the opening briefing, to the hangar, mission 1's flight and its
debriefing, once with framerate=interpolation on a display of RATE frames a
second (--menus-rate, under --fast) and once with framerate=console.
tests/CMakeLists.txt, the menus-rate tests.

From what a development build prints: each screen's view when it changes
(`view: ...`), the mission ends and results, and at the end the menus'
counts (`the menus at the display's rate: ...`).

- both: the same screens in the same order, the same mission ends and the
  same results: the game is the same; and as many of the menus' updates;
- framerate=console: every frame of the menus the game's own, nothing
  kept, drawn again or drawn between: the console's picture;
- framerate=interpolation: RATE / 60 (50 for a PAL release) frames shown for each of the game's, less
  one at most at each screen's change; every scene of the menus but the
  first kept and drawn again; at least 94.4% (PAL: 93.7%) of their primitives found
  in the scene before or kept in place; each change of screen a cut.

    tests/menus_rate.py RATE|motion|options WORK

With `motion` for RATE, the motion trace of RATE 120's frames (WORK's
motion.txt) and of the console's over the same time (baseline-motion.txt)
are compared, by tools/motion.py: nine in ten of the corners drawn
between bend by BETWEEN_LIMIT or less, as the motion between two of the
game's frames is even; at the updates' frames, nine in ten bend no more
than the console's do (their own steps' unevenness, halved). And in the
frames between (between_check): every primitive at the same place in the
updates before and after (by its corners, whatever its texture or colour)
is there in each frame between, not another moved through it; and the
primitives meet where both updates' do, give or take one place (no
cracks), in 19 frames between in 20 (before the frames between kept a
model's faces together, 3 in 4 in the hangar and the briefing's map).

With `options`, the title's OPTION menu at 240 a second
(tests/scripts/menus-options.txt): its frames between as above, no frame
cracked, the highlight moving through its entries; then
framerate=console, set in the menus, in effect there at once, the last four
seconds' frames all the game's own.
"""

import collections
import os
import re
import sys

import release_rates

VIEW = re.compile(r"view: program (\d+) mode (-?\d+) display (\d+)x(\d+) margins (\d+) rows (\d+) menus (\d)")
COUNTS = re.compile(r"the menus at the display's rate: (\d+) frames shown for (\d+) of the game's, (\d+) of "
                    r"them between, (\d+) waits drawing none; scenes kept (\d+), not drawn again (\d+), "
                    r"drawn again (\d+), cuts (\d+); primitives (\d+), found in the scene before (\d+); "
                    r"frames between drawn (\d+); primitives kept in place (\d+), partners refused (\d+), "
                    r"placed by their corners (\d+); changes of screen (\d+)")
GAME = re.compile(r"(mission \d+ (?:flies|ends as \w+)|results: .*)")
NAMES = ("frames", "updates", "between", "waited", "kept", "undrawable", "drawn", "cuts", "prims", "found",
         "drawn_between", "still", "refused", "placed", "screens")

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

    menus = release_rates.vblanks(open(os.path.join(work, "output.txt")).read())
    want = d["updates"] * rate // menus
    check(want - changes <= d["frames"] <= want + 1,
          f"framerate=interpolation: {d['frames']} frames for {d['updates']} updates, {want} at {rate} a second")
    check(d["between"] == d["drawn_between"] == d["frames"] - d["updates"],
          f"{d['between']} of them between")
    check(d["kept"] >= d["updates"] - 1 and d["drawn"] + d["undrawable"] == d["kept"] and d["undrawable"] <= 2,
          f"{d['kept']} scenes kept, {d['drawn']} drawn again, {d['undrawable']} not")
    # Skipping the opening removes a long, easily matched camera path.
    # With the original Triangle+Start skip the same 65-second run matched
    # 868910 of 919594 primitives on USA and 687818 of 733503 on Europe.
    minimum_per_thousand = 937 if menus == 50 else 944
    check((d["found"] + d["still"]) * 1000 >= d["prims"] * minimum_per_thousand,
          f"{d['found']} of {d['prims']} primitives found in the scene before, {d['still']} kept in place")
    check(d["screens"] > 1 and d["cuts"] >= d["screens"],
          f"{d['screens']} changes of screen, each a cut: {d['cuts']} cuts")


def trace_scenes(path):
    """The motion trace's scenes: (label, [(code, corners), ...]), each
    corner to a hundredth of a pixel."""
    scenes = []
    with open(path) as f:
        for line in f:
            t = line.split()
            if not t:
                continue
            if t[0] == "S":
                scenes.append((" ".join(t[2:]), []))
            elif t[0] == "P" and scenes:
                n = int(t[5])
                corners = tuple((round(float(t[6 + i * 3]), 2), round(float(t[7 + i * 3]), 2)) for i in range(n))
                if on_screen(corners):
                    scenes[-1][1].append((t[2], corners))
    return scenes


def on_screen(corners):
    """Whether a primitive's box meets the screen and its widest margins
    (one off it, such as those the game leaves at its coordinates' limit,
    1023, is not looked at)."""
    xs = [x for x, _ in corners]
    ys = [y for _, y in corners]
    return max(xs) >= -400 and min(xs) <= 720 and max(ys) >= -120 and min(ys) <= 360


def joined(prims):
    """Corners on the screen shared by two primitives or more: where they
    meet."""
    at = collections.Counter(c for _, corners in prims for c in set(corners) if on_screen((c,)))
    return sum(1 for n in at.values() if n >= 2)


def between_check(path, most_parted):
    """The frames between two updates: a primitive at the same place in
    both stays there in every frame between, whatever it is (another glyph
    or the same in another colour is not one moved there); and they meet
    where the updates' do, cracks in at most most_parted of the frames."""
    scenes = trace_scenes(path)
    updates = [i for i, (label, _) in enumerate(scenes) if " update " in label]
    kept = missing = frames = parted = 0
    worst = ""
    for a, b in zip(updates, updates[1:]):
        before = set(corners for _, corners in scenes[a][1])
        both = [corners for _, corners in scenes[b][1] if corners in before]
        meet = min(joined(scenes[a][1]), joined(scenes[b][1]))
        for k in range(a + 1, b):
            drawn = set(corners for _, corners in scenes[k][1])
            lost = sum(1 for corners in both if corners not in drawn)
            kept += len(both)
            missing += lost
            if lost and not worst:
                worst = f" (the first at {scenes[k][0]}: {lost})"
            frames += 1
            # (one less can be two things that touched by chance in both)
            parted += joined(scenes[k][1]) < meet - 1
    check(frames > 100 and kept > 1000, f"{frames} frames between, {kept} primitives at a place in both updates")
    check(missing == 0, f"{missing} of them not there in a frame between{worst}")
    check(parted <= frames * most_parted,
          f"{parted} frames between where two or more fewer meet than in both updates, {most_parted:.0%} at most")
    return scenes


def options_check(work):
    """The OPTION menu (tests/scripts/menus-options.txt): the frames
    between; then framerate=console in effect at once, in the menus, and
    from then one frame for each of the game's."""
    out = open(os.path.join(work, "output.txt")).read()
    scenes = between_check(os.path.join(work, "motion.txt"), 0.0)
    check("setting: framerate=console in effect" in out, "framerate=console in effect in the menus")
    last = max(i for i, (label, _) in enumerate(scenes) if " between " in label)
    after = len(scenes) - 1 - last
    check(after >= 4 * 60, f"after it, {after} frames, the game's own, none between")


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
    between_check(os.path.join(work, "motion.txt"), 0.05)


def main():
    what, work = sys.argv[1], sys.argv[2]
    if what == "motion":
        motion_check(work)
    elif what == "options":
        options_check(work)
    else:
        counts(int(what), work)
    if failures:
        sys.exit("menus_rate: %d failed" % len(failures))


if __name__ == "__main__":
    main()

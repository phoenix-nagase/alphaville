#!/usr/bin/env python3
"""Checks the menus in a wide view (docs/architecture.md, "Widescreen"):
the campaign's start played from the boot through the title, the opening
briefing, the hangar, mission 1's flight and its debriefing, once with
widescreen=on and once with widescreen=off, in a window of one shape.
tests/CMakeLists.txt, the menus-wide tests.

From what a development build prints: each screen's view when it changes
(`view: program P mode M display WxH margins N rows R menus K`) and, at the
end, what the menus drew in a wide view (`the menus in a wide view: ...`).

- widescreen=on: the title's and the briefings' screens (the game program,
  modes 2 and 3) have the window's margins (`wide`: columns at the sides,
  `tall`: rows above and below, `square`: none in a 4:3 window); the boot
  program's screens and the movies none, the flight its own; in a window
  not 4:3 the menus drew their 3D past the display, and widened lines and
  shapes to the margins, and their grids' lines past the console's screen
  (`wide` only: the grids' lines are 30 apart across, 60 down);
- widescreen=off: no screen has margins, and nothing was cut, widened or
  drawn past the display: the menus as the console's 4:3, as before;
- both: the same screens in the same order, the same mission ends and the
  same results: the game is the same.

    tests/menus_wide.py wide|tall|square WORK
"""

import os
import re
import sys

VIEW = re.compile(r"view: program (\d+) mode (-?\d+) display (\d+)x(\d+) margins (\d+) rows (\d+) menus (\d)")
COUNTS = re.compile(r"the menus in a wide view: (\d+) frames; their 2D cut at the display's edges (\d+), "
                    r"widened to the margins (\d+); their 3D drawn past the display (\d+); lines past "
                    r"the console's screen (\d+)")
GAME = re.compile(r"(mission \d+ (?:flies|ends as \w+)|results: .*)")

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
        sys.exit("menus_wide: no view lines or counts in " + path)
    game = [re.sub(r"^\S+ s: ", "", g) for g in GAME.findall(out)]
    return views, tuple(int(c) for c in counts.groups()), game


def main():
    kind, work = sys.argv[1], sys.argv[2]
    on, on_counts, on_game = read(os.path.join(work, "output.txt"))
    off, off_counts, off_game = read(os.path.join(work, "baseline.txt"))

    # The screens reached: the title (2), the briefing and the hangar (3),
    # the flight (4), the debriefing (3 again).
    modes = [v[1] for v in on if v[0] == 1]
    order = []
    for m in modes:
        if not order or order[-1] != m:
            order.append(m)
    check(order[:4] == [2, 3, 4, 3], "the title, the briefings, the flight and the debriefing reached (%s)" % order)
    check([(v[0], v[1]) for v in on] == [(v[0], v[1]) for v in off],
          "the same screens in the same order with widescreen on and off")
    check(on_game == off_game and len(on_game) >= 3,
          "the same mission ends and results with widescreen on and off (%d lines)" % len(on_game))

    menus = [v for v in on if v[0] == 1 and v[1] in (2, 3) and v[3] == 480]
    others = [v for v in on if v[0] != 1]
    check(bool(menus) and all(v[6] == 1 for v in menus), "the menus drawn as the menus in a wide view")
    if kind == "wide":
        check(all(v[4] > 0 and v[5] == 0 for v in menus), "the menus with columns at the sides (%s)" %
              sorted(set(v[4] for v in menus)))
    elif kind == "tall":
        check(all(v[4] == 0 and v[5] > 0 for v in menus), "the menus with rows above and below (%s)" %
              sorted(set(v[5] for v in menus)))
    else:
        check(all(v[4] == 0 and v[5] == 0 for v in menus), "the menus without margins in a 4:3 window")
    check(all(v[4] == 0 and v[5] == 0 and v[6] == 0 for v in others),
          "the boot program's screens and the movies at 4:3")

    frames, cut, widened, projected, lines = on_counts
    print("menus in a wide view: %d frames, 2D cut %d, widened %d, 3D past the display %d, grid lines past %d"
          % on_counts)
    check(frames > 1000, "the menus' frames counted (%d)" % frames)
    if kind == "square":
        check(cut == widened == projected == lines == 0, "nothing cut, widened or drawn past the display")
    else:
        check(projected > 0, "the menus' 3D drawn into the margins (%d primitives)" % projected)
        check(widened > 0, "lines and shapes to the display's edges widened to the margins (%d)" % widened)
        check(cut > 0, "the 2D past the display cut at its edges, as the console's (%d)" % cut)
        if kind == "wide":
            check(lines > 0, "the grids' lines past the console's screen shown in the margins (%d)" % lines)

    check(all(v[4] == 0 and v[5] == 0 and v[6] == 0 for v in off), "widescreen=off: no screen with margins")
    check(off_counts == (0, 0, 0, 0, 0), "widescreen=off: nothing cut, widened or drawn past the display %s"
          % (off_counts,))

    if failures:
        sys.exit("menus_wide: %d failed" % len(failures))


main()

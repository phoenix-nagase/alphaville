#!/usr/bin/env python3
"""Checks the picture filters (pictures, movies; docs/hud-vector.md): the filters tests.

    tests/filters.py pictures|movies WORK

WORK/output.txt is a run with the setting and --log text, which says of each
frame how many of the menus' pictures and of a movie's quads were drawn
filtered (PsyCross's counts); WORK/baseline.txt the same run without it.

- pictures: mission 1 from its briefing to its debriefing with
  pictures=scale2x. The menus' frames draw pictures filtered, the flight's
  none (the HUD is not the menus'), and the game's state is the baseline's.
- movies: the start of the game, to the movie after the logos, with
  movies=cubic. Each of the movie's frames draws its two halves filtered.

The baseline draws nothing filtered.
"""

import os
import re
import sys

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def main():
    kind, work = sys.argv[1], sys.argv[2]
    out = open(os.path.join(work, "output.txt")).read()
    base = open(os.path.join(work, "baseline.txt")).read()
    frames = [(int(m.group(1)), int(m.group(2)))
              for m in re.finditer(r"filters: frame: pictures (\d+) movie (\d+)", out)]
    check("filters: frame" not in base, "the baseline draws nothing filtered")
    if kind == "pictures":
        with_pictures = sum(1 for f in frames if f[0] > 0)
        check(with_pictures > 600 and all(f[1] == 0 for f in frames),
              "the menus' frames draw their pictures filtered (%d frames, up to %d pictures a frame)"
              % (with_pictures, max([f[0] for f in frames] or [0])))
        # the flight: from the line that says it flies to the one that says how it ends
        lines = out.splitlines()
        start = next((i for i, l in enumerate(lines) if re.search(r"mission \d+ flies", l)), None)
        end = next((i for i, l in enumerate(lines) if re.search(r"mission \d+ ends as", l)), None)
        check(start is not None and end is not None and end > start, "the mission flies, and ends")
        if start is not None and end is not None:
            flight = sum(1 for l in lines[start:end] if "filters: frame" in l)
            check(flight == 0, "the flight's frames draw none filtered (%d)" % flight)
        state = re.findall(r"state: frame \d+: \w+", out)
        check(len(state) >= 4 and state == re.findall(r"state: frame \d+: \w+", base),
              "the game's state the same as without the filter (%d digests)" % len(state))
    else:
        with_movie = sum(1 for f in frames if f[1] == 2)
        check(with_movie > 300 and all(f[1] in (0, 2) and f[0] == 0 for f in frames),
              "the movie's frames draw its two halves filtered (%d frames)" % with_movie)
    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

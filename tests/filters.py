#!/usr/bin/env python3
"""Checks the picture filters (pictures, text, movies; docs/settings.md): the filters tests.

    tests/filters.py pictures|text|movies WORK

WORK/output.txt is a run with the setting and --log filters, which says of
each frame how many of the menus' pictures, of the text's primitives and of
a movie's quads were drawn filtered (PsyCross's counts); WORK/baseline.txt
the same run without it.

- pictures: mission 1 from its briefing to its debriefing with
  pictures=scale2x. The menus' frames draw pictures filtered, the flight's
  none (the HUD is not the menus'), no text is filtered, and the game's
  state is the baseline's.
- text: the same with text=scale2x. The menus' frames and the flight's
  draw text filtered (the 2D primitives narrower than a picture: the
  fonts' cells, the HUD's numbers and labels), no picture is filtered, and
  the game's state is the baseline's.
- movies: the start of the game, to the movie after the logos, with
  movies=bicubic. Each of the movie's frames draws its two halves filtered.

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


def frames_of(lines):
    """(pictures, text, movie) of each frame of the lines that drew any filtered."""
    return [(int(m.group(1)), int(m.group(2)), int(m.group(3)))
            for m in (re.search(r"filters: frame: pictures (\d+) text (\d+) movie (\d+)", l) for l in lines) if m]


def flight_span(lines):
    """The flight: from the line that says it flies to the one that says how it ends."""
    start = next((i for i, l in enumerate(lines) if re.search(r"mission \d+ flies", l)), None)
    end = next((i for i, l in enumerate(lines) if re.search(r"mission \d+ ends as", l)), None)
    check(start is not None and end is not None and end > start, "the mission flies, and ends")
    return (start, end) if start is not None and end is not None and end > start else None


def same_state(out, base):
    state = re.findall(r"state: frame \d+: \w+", out)
    check(len(state) >= 4 and state == re.findall(r"state: frame \d+: \w+", base),
          "the game's state the same as without the filter (%d digests)" % len(state))


def main():
    kind, work = sys.argv[1], sys.argv[2]
    out = open(os.path.join(work, "output.txt")).read()
    base = open(os.path.join(work, "baseline.txt")).read()
    lines = out.splitlines()
    frames = frames_of(lines)
    check("filters: frame" not in base, "the baseline draws nothing filtered")
    if kind == "pictures":
        with_pictures = sum(1 for f in frames if f[0] > 0)
        check(with_pictures > 600 and all(f[1] == 0 and f[2] == 0 for f in frames),
              "the menus' frames draw their pictures filtered, no text (%d frames, up to %d pictures a frame)"
              % (with_pictures, max([f[0] for f in frames] or [0])))
        span = flight_span(lines)
        if span:
            flight = frames_of(lines[span[0]:span[1]])
            check(not flight, "the flight's frames draw none filtered (%d)" % len(flight))
        same_state(out, base)
    elif kind == "text":
        check(frames and all(f[0] == 0 and f[2] == 0 for f in frames), "no picture or movie filtered")
        span = flight_span(lines)
        if span:
            menus = frames_of(lines[:span[0]] + lines[span[1]:])
            flight = frames_of(lines[span[0]:span[1]])
            menu_text = sum(1 for f in menus if f[1] > 0)
            flight_text = sum(1 for f in flight if f[1] > 0)
            check(menu_text > 300, "the menus' frames draw their text filtered (%d frames, up to %d primitives a "
                  "frame)" % (menu_text, max([f[1] for f in menus] or [0])))
            check(flight_text > 100, "the flight's frames draw the HUD's text filtered (%d frames, up to %d "
                  "primitives a frame)" % (flight_text, max([f[1] for f in flight] or [0])))
        same_state(out, base)
    else:
        with_movie = sum(1 for f in frames if f[2] == 2)
        check(with_movie > 300 and all(f[2] in (0, 2) and f[0] == 0 and f[1] == 0 for f in frames),
              "the movie's frames draw its two halves filtered (%d frames)" % with_movie)
    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

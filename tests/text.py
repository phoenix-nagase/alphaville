#!/usr/bin/env python3
"""Checks text=vector (src/game/text.c, docs/hud-vector.md): the text-vector tests.

    tests/text.py [menus] WORK

WORK/output.txt is a flight with text=vector and --log state,text;
WORK/baseline.txt the same flight with the game's text. With the setting:

- the shapes for the HUD's page are given once its textures are there (the
  page is the one they were made for), the message line's letters with them;
- every frame of the flight, from the second after it starts, draws the
  HUD's text as shapes (20 primitives a frame at least: the tapes' numbers
  alone are more), and no
  part of the page is drawn that has neither a shape nor a place among the
  pictures kept (the marks, the tapes, the arrows);
- a shape is drawn where its sprite is, to the screen's nearest pixel (half
  a pixel of the window at most, an eighth of a console's at these sizes),
  and its ink stays within a console's pixel of the sprite's rectangle;
- the game's state is the baseline's, digest for digest.

With "menus" (the text-menus test: mission 1 from its briefing, through the
hangar and the flight to the debriefing), also: the shapes for the menus'
fonts are given when their page is there (every time the menus come back),
the briefing's and the menus' frames draw their text as shapes, and no part
of the fonts' page is drawn without one.
"""

import os
import re
import sys

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def menus(out):
    given = [int(n) for n in re.findall(r"text: (\d+) shapes for the menus", out)]
    check(len(given) >= 2 and min(given) >= 400,
          "the menus' shapes given each time their page is there (%s)" % ", ".join(str(n) for n in given))
    frames = [(int(m.group(1)), int(m.group(2)))
              for m in re.finditer(r"text: frame: screen 2 drawn (\d+) missed (\d+)", out)]
    drawn = sum(1 for f in frames if f[0] > 0)
    check(drawn > 600, "the menus' frames draw their text as shapes (%d of %d frames)" % (drawn, len(frames)))
    check(sum(f[1] for f in frames) == 0, "no part of the fonts' page drawn without a shape")


def main():
    work = sys.argv[-1]
    with_menus = sys.argv[1] == "menus"
    if with_menus:
        menus(open(os.path.join(work, "output.txt")).read())
    out = open(os.path.join(work, "output.txt")).read()
    base = open(os.path.join(work, "baseline.txt")).read()

    given = re.search(r"text: (\d+) shapes for the HUD", out)
    check(given is not None and int(given.group(1)) >= 220,
          "the HUD's shapes given (%s)" % (given.group(1) if given else "none"))
    message = re.search(r"text: (\d+) shapes with the message line's", out)
    check(message is not None and given is not None and int(message.group(1)) >= int(given.group(1)) + 40,
          "the message line's letters given by the game's table (%s shapes in all)"
          % (message.group(1) if message else "no"))
    check("not the one the shapes are for" not in out, "the HUD's page is the one the shapes are for")

    # the frames of the flight from the second after it starts
    lines = out.splitlines()
    start = next((i for i, l in enumerate(lines) if re.search(r"mission \d+ flies", l)), len(lines))
    frames = [(int(m.group(1)), int(m.group(2)))
              for m in (re.search(r"text: frame: screen 1 drawn (\d+) missed (\d+)", l) for l in lines[start + 2:]) if m]
    check(len(frames) > (100 if with_menus else 300), "the flight's frames logged (%d)" % len(frames))
    if with_menus:
        # the flight ends five seconds in, and the views after it have no HUD
        frames = frames[:120]
    if frames:
        least = min(f[0] for f in frames)
        check(least >= 20, "every frame draws the HUD's text as shapes (%d to %d primitives a frame)"
              % (least, max(f[0] for f in frames)))
        missed = sum(f[1] for f in frames)
        check(missed == 0, "no part of the HUD's page drawn without a shape or a place among those kept (%d)" % missed)

    end = re.findall(r"text: (\d+) primitives drawn as shapes, (\d+) of a page with shapes drawn without one; "
                     r"a shape at most ([\d.]+) of a console's pixel from its primitive's place, its ink ([\d.]+) past",
                     out)
    check(bool(end), "the run's counts said at its end")
    if end:
        drawn, missed, off, past = int(end[-1][0]), int(end[-1][1]), float(end[-1][2]), float(end[-1][3])
        check(drawn > 10000 and missed == 0, "%d primitives drawn as shapes in all, %d missed" % (drawn, missed))
        # half a pixel of the window: of 4.5 to a console's in the flight, of 2.25 down in the menus' 480 lines
        check(off <= (0.23 if with_menus else 0.125),
              "a shape at most %.3f of a console's pixel from its sprite's place" % off)
        check(past <= 1.0, "a shape's ink at most %.3f of a console's pixel past its sprite's rectangle" % past)
    check("text:" not in base.replace("text: 0 primitives", ""), "the baseline draws the game's text")

    state = re.findall(r"state: frame \d+: \w+", out)
    check(len(state) >= (4 if with_menus else 20) and state == re.findall(r"state: frame \d+: \w+", base),
          "the game's state the same as with the game's text (%d digests)" % len(state))

    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

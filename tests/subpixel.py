#!/usr/bin/env python3
"""Checks that a flight's polygons are drawn sub-pixel and their textures in
perspective: tests/CMakeLists.txt, the subpixel test.

    tests/subpixel.py WORK

Reads WORK/output.txt, where a development build prints at --quit how many
polygon vertices it drew where the geometry coprocessor projected them, and
how many in all. Most of a flight's are the 3D scene's; the rest, the
instruments drawn flat, are drawn at whole pixels. Fewer than MIN of them
sub-pixel means the projections are no longer found when their polygons
are drawn, and the scene is snapped to the console's pixels again. It also
prints how many polygons it drew in perspective, those whose corners all
have their depth; fewer than MIN of them means the textures slide again.
And how many polygons had some corners where it projected them and not all:
more than MAX_PARTIAL of them means near polygons are drawn as the console
draws them on some frames and in perspective on others, and their textures
flicker (the subpixel-near test, the demo's low flight over the city).
"""

import os
import re
import sys

MIN = 0.8
MAX_PARTIAL = 0.01


def check(text, what):
    m = re.search(r"(\d+) of (\d+) " + what, text)
    if not m:
        print(f"no count of the {what} in the output")
        return False
    part, total = int(m.group(1)), int(m.group(2))
    share = part / total if total else 0
    print(f"{part} of {total} {what} ({share:.0%}; at least {MIN:.0%})")
    return share >= MIN


def check_partial(text):
    what = "polygons with some corners projected, not all"
    m = re.search(r"(\d+) of (\d+) " + what, text)
    if not m:
        print(f"no count of the {what} in the output")
        return False
    part, total = int(m.group(1)), int(m.group(2))
    share = part / total if total else 0
    print(f"{part} of {total} {what} ({share:.2%}; at most {MAX_PARTIAL:.0%})")
    return share <= MAX_PARTIAL


def main():
    text = open(os.path.join(sys.argv[1], "output.txt"), errors="replace").read()
    ok = check(text, "polygon vertices drawn sub-pixel")
    ok = check(text, "polygons drawn in perspective") and ok
    ok = check_partial(text) and ok
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()

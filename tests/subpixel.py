#!/usr/bin/env python3
"""Checks that a flight's polygons are drawn sub-pixel: tests/CMakeLists.txt,
the subpixel test.

    tests/subpixel.py WORK

Reads WORK/output.txt, where a development build prints at --quit how many
polygon vertices it drew where the geometry coprocessor projected them, and
how many in all. Most of a flight's are the 3D scene's; the rest, the
instruments drawn flat, are drawn at whole pixels. Fewer than MIN of them
sub-pixel means the projections are no longer found when their polygons
are drawn, and the scene is snapped to the console's pixels again.
"""

import os
import re
import sys

MIN = 0.8


def main():
    text = open(os.path.join(sys.argv[1], "output.txt"), errors="replace").read()
    m = re.search(r"(\d+) of (\d+) polygon vertices drawn sub-pixel", text)
    if not m:
        sys.exit("no count of sub-pixel vertices in the output")
    exact, total = int(m.group(1)), int(m.group(2))
    share = exact / total if total else 0
    print(f"{exact} of {total} polygon vertices drawn sub-pixel ({share:.0%}; at least {MIN:.0%})")
    sys.exit(0 if share >= MIN else 1)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Checks what a development build said at quit about the ground the map is
drawn from (src/game/develop/dat00/flt_main.c, which tries every heading at
the camera's height and just above the sea): its box stays inside the grid
of 32 columns and 23 rows the game marks it in, however wide the view
(src/game/view.c widens it with the wide view). tests/CMakeLists.txt, the
map-grid test.

    tests/map_grid.py WORK
"""

import os
import re
import sys


def main():
    out = open(os.path.join(sys.argv[1], "output.txt")).read()
    m = re.search(r"the map's ground at most (\d+) of 32 cells across, (\d+) of 23 rows", out)
    if not m:
        sys.exit("map_grid: the build said nothing of the map's ground")
    cols, rows = int(m.group(1)), int(m.group(2))
    print(f"the map's ground: at most {cols} of 32 columns, {rows} of 23 rows")
    if cols == 0 or cols > 32 or rows > 23:
        sys.exit(1)


if __name__ == "__main__":
    main()

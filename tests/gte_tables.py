#!/usr/bin/env python3
"""Checks that PsyCross's libgte tables are the console's, without the game
or a disc: each table in extern/PsyCross/src/gte/ against the copy the game
links, in Bellissima's src/dat00/libgpu.c (which matches the console's).
rsin and rcos read rsin_tbl, the RotMatrix family rcossin_tbl (whose
cosines are not rsin_tbl's), ratan2 ratan_tbl, SquareRoot0 sqrt_tbl (SQRT
in PsyCross) and the VectorNormal family inv_sqrt_tbl: a table off by one
in one entry steers the game's actors elsewhere (mission 10's formation
climbed past the ceiling with PsyCross's own sine table).
tests/CMakeLists.txt, the gte-tables test.

    tests/gte_tables.py SOURCE
"""

import os
import re
import sys

# PsyCross's name and file, Bellissima's name, and the entries the console
# reads (the game's copies run on into padding)
TABLES = [
    ("rsin_tbl", "rcossin_tbl.h", "rsin_tbl", 1025),
    ("rcossin_tbl", "rcossin_tbl.h", "rcossin_tbl", 8192),
    ("ratan_tbl", "ratan_tbl.h", "ratan_tbl", 1025),
    ("SQRT", "sqrt_tbl.h", "sqrt_tbl", 192),
    ("inv_sqrt_tbl", "sqrt_tbl.h", "inv_sqrt_tbl", 192),
]


def table(text, name, where):
    m = re.search(r"\b" + name + r"\s*\[[^\]]*\]\s*=\s*\{(.*?)\}", text, re.S)
    if not m:
        sys.exit(f"gte_tables: no {name} in {where}")
    values = [int(v, 0) for v in re.findall(r"-?0x[0-9A-Fa-f]+|-?\b\d+\b", m.group(1))]
    return [v - 0x10000 if v > 0x7FFF else v for v in values]


def main():
    source = sys.argv[1]
    game_path = os.path.join(source, "extern", "bellissima", "src", "dat00", "libgpu.c")
    game = open(game_path, encoding="latin-1").read()
    bad = 0
    for ours, header, theirs, count in TABLES:
        path = os.path.join(source, "extern", "PsyCross", "src", "gte", header)
        a = table(open(path, encoding="latin-1").read(), ours, path)
        b = table(game, theirs, game_path)
        if len(a) < count or len(b) < count:
            print(f"{ours}: {len(a)} entries, the game's {len(b)}, {count} read")
            bad += 1
            continue
        off = [i for i in range(count) if a[i] != b[i]]
        print(f"{ours}: {count} entries, {len(off)} unlike the game's {theirs}"
              + (f" (first at {off[0]}: {a[off[0]]}, the game's {b[off[0]]})" if off else ""))
        bad += bool(off)
    if bad:
        sys.exit(1)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Checks the GPU dump of a flight (--gpudump) for textured sprites that run
past their texture page: tests/CMakeLists.txt, the sprite-pages test.

    tests/sprite_pages.py WORK

Reads WORK/flight.psxgpu. A sprite's texture rectangle starts at its u,v
within a 256x256 page; on the console, u+w or v+h past 256 wraps to the
page's other side. The game's flight frames have no such sprite, so one
here is a texture position read wrong: the aircraft's silhouette did, at
u 248, when its u and v were read at the console's offsets.
"""

import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import gpudump  # noqa: E402

SIZES = {0x0: None, 0x1: (1, 1), 0x2: (8, 8), 0x3: (16, 16)}


def sprites(path):
    """(x, y, u, v, w, h) of each textured sprite in the dump at path."""
    pending = []
    for kind, words in gpudump.packets(path):
        if kind != gpudump.GP0:
            continue
        pending.extend(words)
        i = 0
        while i < len(pending):
            n = gpudump.gp0_length(pending, i)
            if n is None or i + n > len(pending):
                break
            cmd = pending[i:i + n]
            c = cmd[0] >> 24
            if 0x60 <= c <= 0x7F and c & 0x04:
                size = SIZES[(c >> 3) & 3]
                w, h = size or (cmd[3] & 0xFFFF, cmd[3] >> 16)
                x, y = cmd[1] & 0xFFFF, cmd[1] >> 16
                yield x, y, cmd[2] & 0xFF, (cmd[2] >> 8) & 0xFF, w, h
            i += n
        pending = pending[i:]


def main():
    path = os.path.join(sys.argv[1], "flight.psxgpu")
    found = list(sprites(path))
    if not found:
        sys.exit(f"{path}: no textured sprites")
    bad = sorted({s for s in found if s[2] + s[4] > 256 or s[3] + s[5] > 256})
    for x, y, u, v, w, h in bad:
        print(f"sprite at {x},{y} size {w}x{h} reads u,v {u},{v}: past its page")
    print(f"{len(found)} textured sprites, {len(bad)} past their page")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()

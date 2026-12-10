#!/usr/bin/env python3
"""Checks how evenly the ground's textures move on the screen as the
aircraft comes down toward the ground and flies low over it, in a flight
flown by tests/scripts/low.txt with --draws 4 and --trace-motion
WORK/motion.txt (the texels test). tools/motion.py --texels follows places
in the ground's textures, every 16 texels, from frame to frame, where the
GPU draws them, whatever polygon draws them:

  - nearly all of them (99 in 100) bend from the line through the frames
    before and after by at most BEND_LIMIT, at the updates' frames and at
    those between;
  - the jumps: a place whose polygons change from one frame to the next
    bends by at most JUMP_LIMIT. Ace Combat 2 cuts a ground cell's
    polygons in four, again and again, as it comes closer (map_subdiv_quad,
    map_subdiv_tri), each cut's places in the texture halved and rounded
    down, so at each cut the texture moves by up to a texel: today they
    bend by up to 2.4 pixels (a step of 4.7), at the cuts nearest the
    camera. JUMP_LIMIT is set just above that, to catch it growing; the
    ground drawn as meshes, uncut (docs/native-3d.md), is to bring it to
    0, and then this limit down with it.

    tests/texels.py WORK
"""

import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import motion  # noqa: E402

BEND_LIMIT = 0.15  # in the console's pixels; 0.07 to 0.12 today, 0.22 with the ground uncut
JUMP_LIMIT = 2.5   # 2.36 today; to be 0 with the ground as meshes (0.5)
KIND = "ground"
SORTS = ("frame between share", "frame update share")


def main(argv):
    out, _ = motion.analyse_texels(os.path.join(argv[1], "motion.txt"), kind=KIND)
    failures = []
    for sort in SORTS:
        r = out.get((KIND, sort))
        where = f"{KIND} at the {sort.split()[1]} frames"
        bends = sorted(b for b, _ in r["bends"]) if r else []
        jumps = sorted(b for b, _ in r["jumps"]) if r else []
        if len(bends) < 50000:
            failures.append(f"{where}: {len(bends)} places in the textures followed, too few")
            continue
        p99 = motion.percentile(bends, 0.99)
        worst = jumps[-1] if jumps else 0.0
        print(f"texels: {where}: {len(bends) + len(jumps)} places followed, 99 in 100 bend {p99:.2f} "
              f"or less; {len(jumps)} jump as their polygons change, nine in ten by "
              f"{motion.percentile(jumps, 0.9):.2f} or less, the most {worst:.2f}")
        if p99 > BEND_LIMIT:
            failures.append(f"{where}: 99 in 100 bend up to {p99:.2f}, more than {BEND_LIMIT}")
        if worst > JUMP_LIMIT:
            failures.append(f"{where}: a jump of {worst:.2f}, more than {JUMP_LIMIT}")
    for f in failures:
        print("texels: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

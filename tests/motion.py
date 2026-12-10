#!/usr/bin/env python3
"""Checks how evenly the sky, the ground and the buildings move from frame
to frame with frames drawn between the game's (docs/refresh-rate.md), in a
flight flown by tests/scripts/turn.txt with --draws 4 and --trace-motion
WORK/motion.txt (the motion test). Their polygons' corners, where PsyCross
draws them between the console's pixels (vertices=precise):

  - bend from the line through the frames before and after by at most
    LIMIT for nine in ten of them, at the updates' frames and at those
    between. The camera's angles placed in whole steps, the ground's cells
    bent by the earth's curve each by its own middle or the sky drawn at
    whole pixels bend them by a third of a pixel or more;
  - are each drawn at a vertex of their own: none borrowed from another
    thing at the same whole pixel (a sky's corner at the ground's, a
    building's at the ground's moves it and leans its texture), and no
    texture in perspective in one frame and not the next;
  - the objects': none of their corners at the whole pixel the game gave
    for want of its vertex, as near the camera, where the geometry
    coprocessor's pixels saturate (as meshes, vertices=native, they have
    none to find again).

tools/motion.py measures them; tests/CMakeLists.txt. KINDS, if given, is
the kinds checked, by commas (the ground, the sky and the buildings when
not; "objects" for the missiles and the aircraft drawn as the others are, the
player's too: the motion-replay test, in the replay after a mission).

    tests/motion.py [KINDS] WORK
"""

import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import motion  # noqa: E402

LIMIT = 0.2  # in the console's pixels
KINDS = ("ground", "sky", "buildings")
SORTS = ("frame between share", "frame update share")


def main(argv):
    out, _ = motion.analyse(os.path.join(argv[-1], "motion.txt"))
    kinds = argv[1].split(",") if len(argv) > 2 else KINDS
    failures = []
    for kind in kinds:
        for sort in SORTS:
            r = out.get((kind, sort))
            where = f"{kind} at the {sort.split()[1]} frames"
            got = sorted(b for b, _ in r["bends"]) if r else []
            if len(got) < 500:
                failures.append(f"{where}: {len(got)} polygons followed, too few")
                continue
            p90 = motion.percentile(got, 0.9)
            print(f"motion: {where}: {len(got)} polygons, nine in ten bend {p90:.2f} or less, "
                  f"{r['borrowed']} corners borrowed, {r['whole']} at whole pixels, {r['flips']} flips")
            if p90 > LIMIT:
                failures.append(f"{where}: nine in ten bend up to {p90:.2f}, more than {LIMIT}")
            if r["borrowed"]:
                failures.append(f"{where}: {r['borrowed']} corners drawn at another thing's vertex")
            if kind == "objects" and r["whole"]:
                failures.append(f"{where}: {r['whole']} corners drawn at the game's whole pixels")
            if r["flips"]:
                failures.append(f"{where}: {r['flips']} polygons in perspective and out")
    for f in failures:
        print("motion: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

#!/usr/bin/env python3
"""Checks how evenly the sky and the ground move from frame to frame with
frames drawn between the game's (docs/refresh-rate.md), in a flight flown
by tests/scripts/turn.txt with --draws 4 and --trace-motion
WORK/motion.txt (the motion test): their polygons' corners, where PsyCross
draws them between the console's pixels (vertices=precise), bend from the
line through the frames before and after by at most LIMIT for nine in ten
of them, at the updates' frames and at those between. The camera's angles
placed in whole steps, the ground's cells bent by the earth's curve each by
its own middle or the sky drawn at whole pixels bend them by a third of a
pixel or more. tools/motion.py measures them; tests/CMakeLists.txt.

    tests/motion.py WORK
"""

import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import motion  # noqa: E402

LIMIT = 0.2  # in the console's pixels
KINDS = ("ground", "sky")


def main(argv):
    found = motion.bends(os.path.join(argv[1], "motion.txt"))
    failures = []
    for kind in KINDS:
        for at_update in (False, True):
            got = sorted(b for b, _ in found.get((kind, at_update), []))
            where = "update" if at_update else "between"
            if len(got) < 500:
                failures.append(f"{kind} at the {where} frames: {len(got)} polygons followed, too few")
                continue
            p90 = motion.percentile(got, 0.9)
            print(f"motion: {kind} at the {where} frames: {len(got)} polygons, nine in ten bend "
                  f"{p90:.2f} or less")
            if p90 > LIMIT:
                failures.append(f"{kind} at the {where} frames: nine in ten bend up to {p90:.2f}, "
                                f"more than {LIMIT}")
    for f in failures:
        print("motion: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

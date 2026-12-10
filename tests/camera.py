#!/usr/bin/env python3
"""Checks the camera's rotation in floating point (docs/native-3d.md): the
camera tests, tests/CMakeLists.txt. One flight flown twice by
tests/scripts/turn.txt with --draws 4 and the motion trace: with the
meshes' camera kept in floating point, the default (WORK/motion.txt), and
with --camera-game, the game's matrix in 4096ths made of whole angles
(WORK/game.txt):

  - between the game's frames the ground's, the buildings' and the other
    aircraft's corners bend from the line through the frames before and
    after by at most LIMIT for nine in ten (the trace's own step is half
    that), and by less than half of what the game's camera bends them;
  - at the game's frames they bend no more than with the game's camera
    (there what bends them is the flight itself: the aircraft turns by
    whole steps of an angle each update, more or fewer from one to the
    next);
  - the player's aircraft seen from behind, which the camera carries, is
    drawn where the game's camera has it: its corners bend the same;
  - no frame fell back on the game's camera, and the cameras were made of
    what the flight has: with the expert controls ("expert") the player's
    attitude, which the game keeps as a matrix; with the others its whole
    angles.

    tests/camera.py [expert] WORK
"""

import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import motion  # noqa: E402

LIMIT = 0.03  # in the console's pixels
KINDS = ("ground", "buildings", "objects")
MADE = re.compile(r"the camera in floats: (\d+) updates from the player's attitude, (\d+) from the direction "
                  r"to a place, (\d+) from its whole angles, (\d+) the look's turn, (\d+) the game's matrix; "
                  r"(\d+) placed by it; (\d+) frames drawn with the game's")


def bends(out, kind, sort):
    r = out.get((kind, f"frame {sort} share"))
    got = sorted(b for b, _ in r["bends"]) if r else []
    return (motion.percentile(got, 0.9), len(got)) if len(got) >= 500 else (None, len(got))


def main(argv):
    work = argv[-1]
    expert = len(argv) > 2 and argv[1] == "expert"
    ours, _ = motion.analyse(os.path.join(work, "motion.txt"))
    game, _ = motion.analyse(os.path.join(work, "game.txt"))
    failures = []
    for kind in KINDS + ("player",):
        for sort in ("between", "update"):
            a, n = bends(ours, kind, sort)
            b, m = bends(game, kind, sort)
            where = f"{kind} at the {sort} frames"
            if a is None or b is None:
                failures.append(f"{where}: {n} and {m} polygons followed, too few")
                continue
            print(f"camera: {where}: nine in ten bend {a:.3f} or less of {n}; with the game's camera {b:.3f} of {m}")
            if kind == "player":
                if abs(a - b) > 0.011:
                    failures.append(f"{where}: bends {a:.3f}, not the game's camera's {b:.3f}")
            elif sort == "between":
                if a > LIMIT:
                    failures.append(f"{where}: bends {a:.3f}, more than {LIMIT}")
                if a * 2 > b:
                    failures.append(f"{where}: bends {a:.3f}, not half the game's camera's {b:.3f}")
            elif a > b + 0.011:
                failures.append(f"{where}: bends {a:.3f}, more than the game's camera's {b:.3f}")
    with open(os.path.join(work, "output.txt"), errors="replace") as f:
        made = MADE.search(f.read())
    if not made:
        failures.append("no count of the cameras kept in floating point")
    else:
        attitude, place, angles, look, matrix, placed, far = (int(x) for x in made.groups())
        print(f"camera: {attitude} updates' cameras from the player's attitude, {angles} from whole angles, "
              f"{matrix} the game's matrix; {placed} placed by their rotation; {far} frames with the game's")
        if far or matrix:
            failures.append(f"{far} frames drawn with the game's camera, {matrix} cameras the game's matrix")
        if expert and attitude < 100:
            failures.append(f"{attitude} cameras from the player's attitude with the expert controls, too few")
        if not expert and attitude:
            failures.append(f"{attitude} cameras from the player's attitude without the expert controls")
        if placed < 100:
            failures.append(f"{placed} cameras behind the aircraft placed by their rotation, too few")
    for f in failures:
        print("camera: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

#!/usr/bin/env python3
"""Checks a flight flown by a script's own game controller (--script's "pad"
lines; src/game/develop.c): the game takes the controller, the player's
aircraft turns while the script pushes the left stick, not before and not
after, and
the cockpit's camera looks where the aircraft points (--log camera).
tests/CMakeLists.txt, the pad-script test.

    tests/pad_script.py WORK
"""

import os
import re
import sys

CAMERA = re.compile(r"camera: [\d.]+ s: frame (\d+): mode (\d+) target (-?\d+) "
                    r"forward (-?\d+) (-?\d+) (-?\d+) player (-?\d+) (-?\d+) (-?\d+)")


def main():
    out = open(os.path.join(sys.argv[1], "output.txt")).read()
    if "game controller: Alphaville script" not in out:
        sys.exit("pad_script: the game did not take the script's controller")
    frames = [tuple(map(int, m.groups())) for m in CAMERA.finditer(out)]
    if not frames:
        sys.exit("pad_script: no camera in the output (--log camera)")
    if not re.search(r"state: frame \d+: [0-9a-f]{8}", out):
        sys.exit("pad_script: no state in the output (--log state)")

    first = frames[0][6:9]
    turned = [f for f in frames if abs(f[7] - first[1]) > 1000]
    print(f"{len(frames)} frames, the aircraft first pointing {first}; "
          f"{len(turned)} frames turned from that")
    if not turned:
        sys.exit("pad_script: the aircraft did not turn with the stick")
    # The script pushes at five seconds: the flight starts at about three
    # and a half, thirty frames a second.
    if turned[0][0] < frames[0][0] + 30:
        sys.exit("pad_script: the aircraft turned before the stick was pushed")
    # Let go at six seconds: the aircraft keeps the attitude it has then.
    still = frames[-60:]
    if any(max(abs(a - b) for a, b in zip(f[6:9], still[0][6:9])) > 50 for f in still):
        sys.exit("pad_script: the aircraft kept turning after the stick was let go")
    for f in frames:
        if f[1] == 1 and f[3:6] != f[6:9]:
            sys.exit(f"pad_script: frame {f[0]}: the cockpit looks {f[3:6]}, "
                     f"the aircraft points {f[6:9]}")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Checks the analog throttle (src/game/replace/dat00/plr_flight.c) in a
flight flown by tests/scripts/throttle.txt in the modern preset, from the
speed that --log speed prints: pulled half way, the speed rises at the
pull's share of the rate it rises at pulled all the way; let go, it comes
back toward the cruising speed. tests/CMakeLists.txt, the throttle test.

    tests/throttle.py WORK
"""

import os
import re
import sys

SPEED = re.compile(r"speed: ([\d.]+) s: frame \d+: speed (-?\d+) throttle (-?\d+)")

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def between(frames, t0, t1):
    return [f for f in frames if t0 <= f[0] <= t1]


def rate(frames, t0, t1):
    """The speed gained a second over t0 to t1, and the throttle then."""
    f = between(frames, t0, t1)
    return (f[-1][1] - f[0][1]) / (f[-1][0] - f[0][0]), f[-1][2]


def main():
    out = open(os.path.join(sys.argv[1], "output.txt")).read()
    frames = [(float(t), int(s), int(g)) for t, s, g in SPEED.findall(out)]
    if not frames:
        sys.exit("throttle: no speed in the output (--log speed)")

    half, g_half = rate(frames, 5.2, 6.2)
    full, g_full = rate(frames, 14.2, 15.2)
    share = -g_half / 4096
    print(f"half pull {g_half}: {half:.0f} a second; all the way {g_full}: {full:.0f} a second")
    check(g_full == -4096 and -4096 < g_half < 0, "the triggers give the game the pull")
    check(full > 0 and abs(half / full - share) < 0.1,
          f"pulled part way, the speed rises at the pull's share ({half / full:.2f}, {share:.2f})")

    let_go = between(frames, 9.5, 13.5)
    check(let_go[-1][1] < let_go[0][1] and all(f[2] == 0 for f in let_go),
          "let go, the speed comes back toward cruising")

    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

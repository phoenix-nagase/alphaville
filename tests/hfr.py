#!/usr/bin/env python3
"""Checks the frames drawn between the game's (docs/refresh-rate.md) in a
flight flown by tests/scripts/look.txt with --draws 3: three frames drawn
for each of the game's updates, and the game's state, as --log state
prints it, and its camera at each update, as --log camera does, the same as
in the run with one frame for each (the baseline). tests/CMakeLists.txt,
the hfr test.

    tests/hfr.py WORK
"""

import os
import re
import sys

STATE = re.compile(r"state: frame (\d+): ([0-9a-f]{8})")
CAMERA = re.compile(r"camera: [\d.]+ s: (frame \d+: .*)")
FRAMES = re.compile(r"develop: (\d+) frames drawn for (\d+) of the flight's;")


def read(path):
    text = open(path, errors="replace").read()
    frames = FRAMES.search(text)
    return (STATE.findall(text), CAMERA.findall(text),
            (int(frames.group(1)), int(frames.group(2))) if frames else None)


def main():
    work = sys.argv[1]
    states, cameras, frames = read(os.path.join(work, "output.txt"))
    base_states, base_cameras, base_frames = read(os.path.join(work, "baseline.txt"))
    failures = []

    if not frames or not base_frames:
        failures.append("no count of the frames drawn (--quit prints it)")
    else:
        drawn, updates = frames
        if updates < 600 or drawn != 3 * updates:
            failures.append(f"{drawn} frames drawn for {updates} updates, not 3 for each")
        if base_frames[0] != base_frames[1]:
            failures.append(f"the baseline drew {base_frames[0]} frames for {base_frames[1]} updates")
        print(f"hfr: {drawn} frames drawn for {updates} updates; baseline {base_frames[0]} for "
              f"{base_frames[1]}")

    if len(states) < 20:
        failures.append(f"{len(states)} states logged, too few (--log state)")
    elif states != base_states:
        first = next((a, b) for a, b in zip(states + [None] * 99, base_states + [None] * 99) if a != b)
        failures.append(f"the state differs from the baseline's: {first[0]} against {first[1]}")
    else:
        print(f"hfr: {len(states)} states the same as the baseline's")

    if len(cameras) < 600:
        failures.append(f"{len(cameras)} camera lines, too few (--log camera)")
    elif cameras != base_cameras:
        first = next((a, b) for a, b in zip(cameras, base_cameras) if a != b)
        failures.append(f"the camera differs from the baseline's: {first[0]} against {first[1]}")
    else:
        print(f"hfr: {len(cameras)} camera lines the same as the baseline's")

    for f in failures:
        print("hfr: " + f)
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()

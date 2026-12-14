#!/usr/bin/env python3
"""Checks the touch controls (src/platform/touch.c) by a script's fingers
(tests/scripts/touch.txt) against the same moves made by the script's game
controller (tests/scripts/touch-baseline.txt), in mission 1's flight:

- the touch run: the controls shown at the first touch of the screen, with
  the default settings; the stick taken by a finger on its side of the
  screen, the cross button pressed and let go when the finger slides off
  it, the controls shown again with the opacity the script set, and the
  settings menu opened by their button, which hides them;
- the game sees the same: its state (--log state) and its camera (--log
  camera) the same in both runs, and the aircraft turned by the stick;
- the baseline: with a game controller connected the controls are never
  shown and take no finger.
tests/CMakeLists.txt, the touch test.

The touch-always test: the baseline's script (the game controller and the
fingers) with touch = always: the controls are shown from the start with
the game controller connected, before any touch, and take the fingers.

    tests/touch.py [always] WORK
"""

import os
import re
import sys

CAMERA = re.compile(r"camera: [\d.]+ s: frame (\d+): mode \d+ target -?\d+ "
                    r"forward -?\d+ -?\d+ -?\d+ player (-?\d+) (-?\d+) (-?\d+)")


def lines(text, pattern):
    return [line for line in text.splitlines() if re.search(pattern, line)]


def always(work):
    out = open(os.path.join(work, "output.txt")).read()
    touch = [l.split("touch: ", 1)[1] for l in lines(out, r"alphaville: touch: ")]
    print("touch:", "; ".join(touch))
    if "game controller: Alphaville script" not in out:
        sys.exit("touch-always: no game controller of the script's")
    wanted = ["shown, buttons on the right, size 1.00, opacity 0.50",
              "a touch screen",
              "down on stick",
              "down on cross",
              "shown, buttons on the right, size 1.00, opacity 0.75",
              "down on menu",
              "hidden: the menu"]
    at = 0
    for w in wanted:
        try:
            at = touch.index(w, at) + 1
        except ValueError:
            sys.exit(f"touch-always: no \"touch: {w}\" in its order in the output")
    if "hidden: a game controller" in out:
        sys.exit("touch-always: hidden for the game controller")
    if "alphaville: menu: opened" not in out:
        sys.exit("touch-always: the menu's touch button did not open it")


def main():
    if sys.argv[1] == "always":
        always(sys.argv[2])
        return
    work = sys.argv[1]
    out = open(os.path.join(work, "output.txt")).read()
    base = open(os.path.join(work, "baseline.txt")).read()

    touch = [l.split("touch: ", 1)[1] for l in lines(out, r"alphaville: touch: ")]
    print("touch:", "; ".join(touch))
    wanted = ["a touch screen",
              "shown, buttons on the right, size 1.00, opacity 0.50",
              "down on stick",
              "up from stick at 0 0",
              "down on cross",
              "slid from cross to nothing",
              "up from nothing",
              "shown, buttons on the right, size 1.00, opacity 0.75",
              "down on menu",
              "hidden: the menu"]
    at = 0
    for w in wanted:
        try:
            at = touch.index(w, at) + 1
        except ValueError:
            sys.exit(f"touch: no \"touch: {w}\" in its order in the output")
    if "alphaville: menu: opened" not in out:
        sys.exit("touch: the menu's touch button did not open it")

    if "game controller: Alphaville script" not in base:
        sys.exit("touch: the baseline has no game controller of the script's")
    if "touch: a touch screen" not in base:
        sys.exit("touch: the baseline's fingers did not reach the touch controls")
    if re.search(r"touch: (shown|down)", base):
        sys.exit("touch: shown, or a finger taken, with a game controller connected")

    for name, pattern in (("state", r"state: frame \d+: "), ("camera", r"camera: ")):
        a, b = lines(out, pattern), lines(base, pattern)
        if not a:
            sys.exit(f"touch: no {name} in the output")
        if a != b:
            first = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
            sys.exit(f"touch: the {name} differs from the controller's ({len(a)} lines, {len(b)}), "
                     f"first at {first}:\n  {a[first] if first < len(a) else ''}\n  "
                     f"{b[first] if first < len(b) else ''}")
        print(f"{name}: {len(a)} lines, the same as the controller's")

    frames = [tuple(map(int, m.groups())) for m in CAMERA.finditer(out)]
    turned = [f for f in frames if abs(f[2] - frames[0][2]) > 1000]
    print(f"{len(frames)} frames, {len(turned)} turned by the stick")
    if not turned:
        sys.exit("touch: the aircraft did not turn with the touch stick")


if __name__ == "__main__":
    main()

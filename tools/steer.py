#!/usr/bin/env python3
"""Makes a script that flies at a mission's targets (tests/scripts/hits-*.txt)
from one whose "steer" lines turn the player's aircraft toward them.

A development build's script line "SECONDS steer on" (to "steer off") moves
the script's left stick toward the player's target at each of the game's
steps and fires a missile when locked on, with the console's logic, and
prints each change as a script's pad line (docs/release.md, --script). This flies SCRIPT on mission N with the
console's logic and writes SCRIPT's lines with the steer lines replaced by
those pad lines: the same flight, at the game's steps, with any logic, for
the tests that need missiles locked on and hitting (the aim tests).

    tools/steer.py ALPHAVILLE DISC N SCRIPT OUT [--seconds 45]

It prints the missiles fired at a target and the frames of each.
"""

import argparse
import os
import re
import subprocess
import sys
import tempfile

STEER = re.compile(r"alphaville: steer: ([\d.]+) pad (\w+) (-?[\d.]+)")


def main():
    p = argparse.ArgumentParser()
    p.add_argument("alphaville")
    p.add_argument("disc")
    p.add_argument("mission", type=int)
    p.add_argument("script")
    p.add_argument("out")
    p.add_argument("--seconds", type=int, default=45)
    a = p.parse_args()
    with tempfile.TemporaryDirectory() as prefs:
        # the console's logic, which steer lines need, and the game's own
        # retargeting, as the tests that fly the scripts have them (1.0's
        # defaults are framerate=deltatime and retarget=manual)
        with open(os.path.join(prefs, "alphaville.cfg"), "w") as f:
            f.write("framerate=console\nretarget=original\n")
        r = subprocess.run([os.path.abspath(a.alphaville), "--fast", "--disc", a.disc, "--mission", str(a.mission),
                            "--fly", "--quit", str(a.seconds), "--script", a.script, "--log", "aim"],
                           capture_output=True, text=True, errors="replace",
                           env=dict(os.environ, ALPHAVILLE_PREFS=prefs))
    if r.returncode or "--script:" in r.stderr:
        print(r.stdout[-2000:] + r.stderr[-2000:])
        return 1
    steered = [(float(m[1]), f"{m[1]} pad {m[2]} {m[3]}") for m in STEER.finditer(r.stdout)]
    lines, head = [], []
    for line in open(a.script):
        words = line.split("#")[0].split()
        if len(words) >= 2 and words[1] == "steer":
            continue
        if words:
            lines.append((float(words[0]), line.rstrip("\n")))
        elif not lines:
            head.append(line.rstrip("\n"))
    # in time order, the script's own first at the same time
    merged = sorted(lines + steered, key=lambda x: x[0])
    with open(a.out, "w") as f:
        f.write("\n".join(head + [f"# made by tools/steer.py from {os.path.basename(a.script)} on mission "
                                  f"{a.mission}: its steer lines flown with the console's logic"]
                          + [line for _, line in merged]) + "\n")
    targets = {}
    for m in re.finditer(r"aim: frame (\d+) missiles((?: \d+:\d+)*)", r.stdout):
        for pair in m[2].split():
            slot, target = pair.split(":")
            targets.setdefault(target, set()).add(int(m[1]))
    print(f"steer: mission {a.mission}: {len(steered)} pad lines; frames with a missile on each target: "
          + (", ".join(f"{t}: {len(f)}" for t, f in sorted(targets.items())) or "none"))
    return 0


if __name__ == "__main__":
    sys.exit(main())

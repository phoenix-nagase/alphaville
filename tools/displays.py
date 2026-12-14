#!/usr/bin/env python3
"""framerate=deltatime on every kind of display (docs/testing.md, the displays
tests): flies mission 4's combat (tests/scripts/combat.txt) once with the
console's logic and then with a development build's frame times for each
display (--logic-dt display:R[:KIND], the scripts' lines at the game's
steps), checks each against the console's logic by tests/displays.py, and
prints a line for each display.

    tools/displays.py ALPHAVILLE DISC [--displays steady-60,vrr-144,...]
                      [--mission 4] [--seconds 45] [--jobs 3] [--work DIR]
                      [--dtcheck PATH] [--check-only]

The displays: steady-R (60, 75, 120, 144, 165, 240: every frame on time),
vrr-R (a display whose rate varies, 48 a second to R), free-R (vertical
sync off), switch (144, 60 and 144 again, 10 seconds each: the window
dragged between two displays), slow (20 to 29 frames a second on a 60 a
second display), stall (144 a second with stalls of a tenth of a second to
5), jitter-R (frames late and early, dropped, hitches, the window moved).
The tests run some (tests/CMakeLists.txt); this runs them all, and with
--dtcheck, Stagecoach's tools/dtcheck.py, also measures the camera's and
the player's aircraft's motion from frame to frame by its smooth check.
Each run's files stay in WORK (displays-work in the current folder by
default).
"""

import argparse
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.join(HERE, "..", "tests")

DISPLAYS = {
    "steady-60": ("display:60", "steady"),
    "steady-75": ("display:75", "steady"),
    "steady-120": ("display:120", "steady"),
    "steady-144": ("display:144", "steady"),
    "steady-165": ("display:165", "steady"),
    "steady-240": ("display:240", "steady"),
    "vrr-144": ("display:144:vrr", "vrr"),
    "vrr-240": ("display:240:vrr", "vrr"),
    "free-60": ("display:60:free", "free"),
    "free-144": ("display:144:free", "free"),
    "switch": ("display:144,60,144", "switch"),
    "slow": ("display:60:slow", "slow"),
    "stall": ("display:144:stall", "stall"),
    "jitter-144": ("display:144:jitter", "jitter"),
    "jitter-60": ("display:60:jitter", "jitter"),
}
LOGS = "state,camera,clock,others"
# a frame drawn and a game step's end, for dtcheck.py smooth; the frames
# from the flight's fourth game step, after the aircraft's start from rest
# (the game's decision at a whole time: tests/others.py leaves it out too)
FRAME = (r"others: frame (?P<step>[4-9]|\d\d+) logic (?P<time>[\d.]+) shows [-\d.]+ phase \w+ how \d+ "
         r"camera (?P<cx>-?\d+) (?P<cy>-?\d+) (?P<cz>-?\d+) forward -?\d+ -?\d+ -?\d+ "
         r"player (?P<px>-?\d+) (?P<py>-?\d+) (?P<pz>-?\d+)")
STEP = FRAME.replace("frame (?P<step>[4-9]|\\d\\d+)", "step (?P<step>\\d+)").replace("(?P<time>[\\d.]+)", "[\\d.]+")


def run(exe, disc, folder, args, out, settings=None):
    os.makedirs(os.path.join(folder, "prefs"), exist_ok=True)
    if settings:
        with open(os.path.join(folder, "prefs", "alphaville.cfg"), "w") as f:
            f.write(settings + "\n")
    env = dict(os.environ, ALPHAVILLE_PREFS=os.path.join(folder, "prefs"))
    with open(os.path.join(folder, out), "w") as f:
        r = subprocess.run([exe, "--fast", "--disc", disc] + args, stdout=f, stderr=subprocess.STDOUT, env=env)
    return r.returncode


def smooth(dtcheck, output):
    """dtcheck.py smooth's line for the camera and the player's aircraft."""
    out = []
    for name, vector in (("camera", "cx,cy,cz"), ("player", "px,py,pz")):
        r = subprocess.run([sys.executable, dtcheck, "smooth", output, "--frame", FRAME, "--step", STEP,
                            "--vector", vector, "--cut", str(0x400000), "--slack", "96"],
                           capture_output=True, text=True)
        m = re.search(r"of its share: ([\d.]+) \(99th percentile ([\d.]+)\)", r.stdout)
        out.append(f"{name} {m.group(1)} (p99 {m.group(2)}){'' if r.returncode == 0 else ' FAILED'}"
                   if m else f"{name}: {r.stdout.strip() or r.stderr.strip()}")
    return "; dtcheck smooth, the most of a frame's share: " + ", ".join(out)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("alphaville")
    p.add_argument("disc")
    p.add_argument("--displays", default=",".join(DISPLAYS))
    p.add_argument("--mission", type=int, default=4)
    p.add_argument("--seconds", type=int, default=45)
    p.add_argument("--jobs", type=int, default=3)
    p.add_argument("--work", default="displays-work")
    p.add_argument("--dtcheck")
    p.add_argument("--check-only", action="store_true", help="check the runs already in WORK again")
    a = p.parse_args()
    exe, disc, work = os.path.abspath(a.alphaville), os.path.abspath(a.disc), os.path.abspath(a.work)
    flight = ["--mission", str(a.mission), "--fly", "--quit", str(a.seconds), "--script",
              os.path.join(TESTS, "scripts", "combat.txt"), "--log"]
    base = os.path.join(work, "console")
    if not a.check_only and run(exe, disc, base, flight + [LOGS], "output.txt"):
        print("displays: the console's logic's run failed")
        return 1

    def one(name):
        dt, kind = DISPLAYS[name]
        folder = os.path.join(work, name)
        if not a.check_only and run(exe, disc, folder, flight + [LOGS + ",display", "--logic-dt", dt, "--pad-steps"], "output.txt",
               "framerate=deltatime"):
            return name, 1, "the run failed"
        r = subprocess.run([sys.executable, os.path.join(TESTS, "displays.py"), kind,
                            os.path.join(base, "output.txt"), folder], capture_output=True, text=True)
        with open(os.path.join(folder, "check.txt"), "w") as f:
            f.write(r.stdout + r.stderr)
        lines = [l for l in r.stdout.splitlines() if l.startswith("displays: ")]
        said = lines[0][len("displays: "):] if lines else r.stdout.strip()[-200:]
        if r.returncode:
            said += " | " + " | ".join(l[len("displays: "):] for l in lines[1:])
        if a.dtcheck:
            said += smooth(a.dtcheck, os.path.join(folder, "output.txt"))
        return name, r.returncode, said

    failed = 0
    with ThreadPoolExecutor(a.jobs) as pool:
        for name, rc, said in pool.map(one, a.displays.split(",")):
            failed += rc != 0
            print(f"{name}: {'ok' if rc == 0 else 'FAILED'}: {said}", flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

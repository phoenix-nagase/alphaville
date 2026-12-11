#!/usr/bin/env python3
"""What a frame costs, with each graphics setting (docs/native-3d.md, "Frame cost").

    tools/frametime.py GAME DISC [--scenes city,canyon] [--sizes 1280x960,2560x1920]
                       [--settings default,vertices=precise,...] [--prefs DIR]

Runs a development build of the game (GAME) once for each scene, window size
and setting, on its own time (--fast, the window hidden), and times the
frames of a few seconds of the scene (--frame-times): each frame's wall time
(the host's time for it, the CPU's and the GPU's work overlapping), the main
thread's CPU time, and the GPU's, from a timer query around the frame's GL
commands. Prints a table of the medians (and the GPU's 90th percentile), in
milliseconds.

The scenes: city, the title's demo low through its city; canyon, mission 16's
river canyon at its start; sea, mission 1's start, high over the open sea
(not among the default scenes: --scenes city,canyon,sea). Each setting is a line of alphaville.cfg
(docs/settings.md), "default" for none; each run starts from the defaults
with that line alone. DISC is the player's disc image; nothing of it is kept.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

SCENES = {
    # the demo flies over its city from 102 s of the game's time
    "city": ["--quit", "111", "--frame-times", "103:7"],
    # mission 16's flight starts low in its canyon, over the river
    "canyon": ["--mission", "16", "--fly", "--quit", "9", "--frame-times", "3:5"],
    # mission 1's flight starts high over the open sea, islands ahead: the
    # most ground in view, for the draw distance (distance=far)
    "sea": ["--mission", "1", "--fly", "--quit", "9", "--frame-times", "3:5"],
}
DEFAULT_SETTINGS = ["default", "vertices=precise", "filtering=smooth", "edges=console", "far=console",
                    "depth=off", "lines=console", "sprites=console", "shading=console", "distance=far",
                    "distance=farther"]
LINE = re.compile(r"frame times at (\d+)x(\d+), (\d+) frames: (.*)")
PART = re.compile(r"(frame|cpu|gpu) median ([\d.]+) 90% ([\d.]+) mean ([\d.]+)")


def run(game, disc, scene, size, setting, prefs_root):
    prefs = tempfile.mkdtemp(prefix="frametime-", dir=prefs_root)
    if setting != "default":
        with open(os.path.join(prefs, "alphaville.cfg"), "w") as f:
            f.write(setting + "\n")
    env = dict(os.environ, ALPHAVILLE_PREFS=prefs)
    args = [game, "--fast", "--disc", disc, "--window", size] + SCENES[scene]
    out = subprocess.run(args, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         universal_newlines=True, check=False).stdout
    for line in out.splitlines():
        m = LINE.search(line)
        if m:
            times = {p[0]: (float(p[1]), float(p[2])) for p in PART.findall(m.group(4))}
            return int(m.group(3)), times
    sys.exit("frametime: no frame times from %s at %s with %s:\n%s" % (scene, size, setting, out[-2000:]))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("game")
    parser.add_argument("disc")
    parser.add_argument("--scenes", default="city,canyon")
    parser.add_argument("--sizes", default="1280x960,2560x1920")
    parser.add_argument("--settings", default=",".join(DEFAULT_SETTINGS))
    parser.add_argument("--prefs", help="where the runs' settings folders go (a temporary folder)")
    a = parser.parse_args()

    for scene in a.scenes.split(","):
        if scene not in SCENES:
            sys.exit("frametime: the scenes are %s" % ", ".join(SCENES))
    prefs_root = a.prefs or tempfile.mkdtemp(prefix="frametime-")
    print("| scene | window | setting | frames | frame | cpu | gpu | gpu 90% |")
    print("|---|---|---|---|---|---|---|---|")
    for scene in a.scenes.split(","):
        for size in a.sizes.split(","):
            for setting in a.settings.split(","):
                n, t = run(a.game, a.disc, scene, size, setting, prefs_root)
                gpu = t.get("gpu", (float("nan"), float("nan")))
                print("| %s | %s | %s | %d | %.2f | %.2f | %.2f | %.2f |" % (
                    scene, size, setting, n, t["frame"][0], t["cpu"][0], gpu[0], gpu[1]))
                sys.stdout.flush()


if __name__ == "__main__":
    main()

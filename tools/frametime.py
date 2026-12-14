#!/usr/bin/env python3
"""What a frame costs, with each graphics setting (docs/native-3d.md, "Frame cost").

    tools/frametime.py GAME DISC [--scenes city,canyon] [--sizes 1280x960,2560x1920]
                       [--settings default,vertices=precise,...] [--display RATE]
                       [--parts] [--prefs DIR]

Runs a development build of the game (GAME) once for each scene, window size
and setting, on its own time (--fast, the window hidden), and times the
frames of a few seconds of the scene (--frame-times): each frame's wall time
(the host's time for it, the CPU's and the GPU's work overlapping), the main
thread's CPU time, and the GPU's, from a timer query around the frame's GL
commands. Prints a table of the medians (and the GPU's 90th percentile), in
milliseconds.

The scenes: city, the title's demo low through its city; canyon, mission 16's
river canyon at its start; sea, mission 1's start, high over the open sea;
m4 and m25, missions 4 and 25 from 15 seconds into the flight, many
targets ahead (4's the most draw calls of the campaign's flights); m7,
mission 7's, the most vertices with drawdistance=farther (37 thousand a frame
at 1280x960); hills, mission 8's start, level over hills to the horizon;
none of these among the default scenes
(--scenes city,canyon,sea,hills,m4,m25,m7). The draw distance looking at
the horizon in a wide window: --scenes sea,hills --sizes
2560x1080,3440x1440 --settings default,drawdistance=far,drawdistance=farther
(docs/draw-distance.md). Each setting
is a line of alphaville.cfg (docs/settings.md), "default" for none, several
joined by "+" (drawdistance=far+msaa=off); each run starts from the
defaults with those lines alone.

--display RATE draws each frame as framerate=deltatime do on
a display of RATE frames a second (--logic-dt display:RATE): a logic step and
a frame drawn for each of its frames, rather than the game's 30 a second.
--parts adds a second table: the medians of the frame's parts, in
milliseconds of the main thread (the game's drawing, PsyCross's parsing of
its tables, the far ground's copies made, the vertices uploaded, the draw
calls, VRAM's uploads, the pictures read back, and the frame shown, the
swap, which waits for the GPU), and the counts a frame
(the GL's draw calls, the vertices, the state changes, the uniforms set,
VRAM's uploads, the read-backs and the far ground's averaged copies made:
their medians, and the most).
DISC is the player's disc image; nothing of it is kept.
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
    # most ground in view, for the draw distance (drawdistance=far)
    "sea": ["--mission", "1", "--fly", "--quit", "9", "--frame-times", "3:5"],
    # mission 8's starts level over the hills toward the horizon: the far
    # ground's hillsides one behind another, at every distance
    "hills": ["--mission", "8", "--fly", "--quit", "9", "--frame-times", "3:5"],
    # many targets ahead; the most vertices (the docstring)
    "m4": ["--mission", "4", "--fly", "--quit", "25", "--frame-times", "15:8"],
    "m25": ["--mission", "25", "--fly", "--quit", "25", "--frame-times", "15:8"],
    "m7": ["--mission", "7", "--fly", "--quit", "25", "--frame-times", "15:8"],
}
DEFAULT_SETTINGS = ["default", "vertices=precise", "bilinear=on", "msaa=off", "mipmapping=off",
                    "depthbuffer=off", "thinlines=off", "sharpbilinear=off", "pixellighting=off", "drawdistance=far",
                    "drawdistance=farther"]
LINE = re.compile(r"frame times at (\d+)x(\d+), (\d+) frames: (.*)")
PART = re.compile(r"(\w+) median ([\d.]+) 90% ([\d.]+) mean ([\d.]+)")
PARTS = re.compile(r"frame parts: (.*)")
COUNTS = re.compile(r"frame counts: (.*)")
COUNT = re.compile(r"(\w+) median (\d+) max (\d+)")
PART_NAMES = ["game", "parse", "far", "upload", "draw", "vram", "readback", "swap"]
COUNT_NAMES = ["draws", "vertices", "states", "uniforms", "uploads", "readbacks", "farcopies"]


def run(game, disc, scene, size, setting, prefs_root, display):
    prefs = tempfile.mkdtemp(prefix="frametime-", dir=prefs_root)
    lines = [] if setting == "default" else setting.split("+")
    if display:
        lines += ["framerate=interpolation", "framerate=deltatime"]
    with open(os.path.join(prefs, "alphaville.cfg"), "w") as f:
        f.write("".join(line + "\n" for line in lines))
    env = dict(os.environ, ALPHAVILLE_PREFS=prefs)
    args = [game, "--fast", "--disc", disc, "--window", size] + SCENES[scene]
    if display:
        args += ["--logic-dt", "display:%d" % display]
    out = subprocess.run(args, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         universal_newlines=True, check=False).stdout
    result = None
    parts, counts = {}, {}
    for line in out.splitlines():
        m = LINE.search(line)
        if m:
            times = {p[0]: (float(p[1]), float(p[2])) for p in PART.findall(m.group(4))}
            result = int(m.group(3)), times
        m = PARTS.search(line)
        if m:
            parts = {p[0]: float(p[1]) for p in PART.findall(m.group(1))}
        m = COUNTS.search(line)
        if m:
            counts = {c[0]: (int(c[1]), int(c[2])) for c in COUNT.findall(m.group(1))}
    if not result:
        sys.exit("frametime: no frame times from %s at %s with %s:\n%s" % (scene, size, setting, out[-2000:]))
    return result + (parts, counts)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("game")
    parser.add_argument("disc")
    parser.add_argument("--scenes", default="city,canyon")
    parser.add_argument("--sizes", default="1280x960,2560x1920")
    parser.add_argument("--settings", default=",".join(DEFAULT_SETTINGS))
    parser.add_argument("--display", type=int, default=0,
                        help="framerate=deltatime on a display of this rate")
    parser.add_argument("--parts", action="store_true", help="the frame's parts and counts too")
    parser.add_argument("--prefs", help="where the runs' settings folders go (a temporary folder)")
    a = parser.parse_args()

    for scene in a.scenes.split(","):
        if scene not in SCENES:
            sys.exit("frametime: the scenes are %s" % ", ".join(SCENES))
    prefs_root = a.prefs or tempfile.mkdtemp(prefix="frametime-")
    print("| scene | window | setting | frames | frame | cpu | gpu | gpu 90% |")
    print("|---|---|---|---|---|---|---|---|")
    rows = []
    for scene in a.scenes.split(","):
        for size in a.sizes.split(","):
            for setting in a.settings.split(","):
                n, t, parts, counts = run(a.game, a.disc, scene, size, setting, prefs_root, a.display)
                gpu = t.get("gpu", (float("nan"), float("nan")))
                print("| %s | %s | %s | %d | %.2f | %.2f | %.2f | %.2f |" % (
                    scene, size, setting, n, t["frame"][0], t["cpu"][0], gpu[0], gpu[1]))
                sys.stdout.flush()
                rows.append((scene, size, setting, parts, counts))
    if not a.parts:
        return
    print()
    print("| scene | window | setting | %s | %s |" % (" | ".join(PART_NAMES), " | ".join(COUNT_NAMES)))
    print("|---|---|---|%s" % ("---|" * (len(PART_NAMES) + len(COUNT_NAMES))))
    for scene, size, setting, parts, counts in rows:
        print("| %s | %s | %s | %s | %s |" % (
            scene, size, setting,
            " | ".join("%.2f" % parts[p] if p in parts else "" for p in PART_NAMES),
            " | ".join("%d (%d)" % counts[c] if c in counts else "" for c in COUNT_NAMES)))


if __name__ == "__main__":
    main()

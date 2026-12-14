#!/usr/bin/env python3
"""Checks the settings changed during play (src/platform/settings.c, src/game/config.c,
src/platform/overlay.cpp).

The settings test: a flight in which tests/scripts/settings.txt changes
every setting each way (its "set" lines, as a setting's key or the menu
changes it). Each change is saved and in effect at the next frame (FRAME
settings) or the next step of the game's (framerate and logic), and each
frame drawn after it shows what it changes, by --log settings: the meshes
drawn, the vertices between the console's pixels, the polygons in
perspective, the cells faded by the pixel, the render target's samples, the view's size, the HUD's
corners and lines, the 2D primitives drawn sharp and those drawn as the port's shapes (text), the background's fills, the aircraft's whole model and its faces lit by the sun, the trace kept, the
ground drawn past the console's distance (distance), the frames
for each update and the logic's steps, and the sound's resampling. The game's state, by --log state,
is the one of the baseline's run, without the changes, and PsyCross's log
repeats no line (as it would if it said something of every frame).

The settings-menu test: tests/scripts/settings-menu.txt presses dither's
key twice, opens the menu with F1, moves down to filtering and chooses its
second value by the keys, and closes the menu with Escape, then opens and
closes it with F1; the script's controller holds the throttle while the
menu is open, which the game must not see: its state is the baseline's.

The settings-menu-pad test: tests/scripts/settings-menu-pad.txt does the
same by the script's game controller alone: back and start held together
open the menu, the direction pad moves down to filtering and to its second
value, A chooses it, B closes the menu; then the system's Back (Android's
back button, AC Back) and the guide button each open and close it. The
game is given none of it (the chord's buttons, the throttle held while the
menu is open, B held as it closes): its state is the baseline's.

    tests/settings.py [menu|pad] WORK
"""

import os
import re
import sys

FRAME = re.compile(r"settings: frame (\d+) at ([\d.]+) s: (.*?); meshes (\d+) subpixel (\d+) of (\d+) "
                   r"perspective (\d+) of (\d+) samples (\d+) whole (\d+) fogged (\d+) view (\d+)x(\d+) anchored (\d) "
                   r"line ([\d.]+) sharp (\d+) fills (\d+) aircraft whole (\d) trace (\d+) resample (\d) "
                   r"past cells (\d+) faces (\d+) objects (\d+) models (\d+) effects (\d+); "
                   r"frames (\d+) updates (\d+) logic (\d+); sunlit (\d+) lit corners (\d+)")

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


class Frame:
    def __init__(self, m):
        g = m.groups()
        self.n = int(g[0])
        self.t = float(g[1])
        self.values = dict(kv.split("=") for kv in g[2].split())
        (self.meshes, self.exact, self.total, self.persp, self.ptotal, self.samples, self.whole, self.fogged,
         self.width, self.height, self.anchored) = (int(x) for x in g[3:14])
        self.line = float(g[14])
        (self.sharp, self.fills, self.aircraft, self.trace, self.resample, self.past_cells, self.past_faces,
         self.past_objects, self.past_models, self.past_effects, self.frames, self.updates,
         self.logic, self.sunlit, self.lit) = (int(x) for x in g[15:30])
        # text=vector: the primitives drawn as the port's shapes (after the line's other numbers)
        shapes = re.search(r"; shapes (\d+) pictures \d+ movie \d+$", m.string)
        self.shapes = int(shapes.group(1)) if shapes else 0


# What a frame drawn with each value shows (f: the frame, first: the
# flight's first frames, before any change).
EFFECTS = {
    ("vertices", "precise"): lambda f, first: f.meshes == 0 and f.exact > 0,
    ("vertices", "console"): lambda f, first: f.meshes == 0 and f.exact == 0 and f.total > 0,
    ("vertices", "native"): lambda f, first: f.meshes > 0 and f.exact > 0,
    ("textures", "console"): lambda f, first: f.meshes == 0 and f.persp == 0 and f.ptotal > 0,
    ("textures", "perspective"): lambda f, first: f.meshes > 0 and f.persp > 0,
    ("shading", "console"): lambda f, first: f.fogged == 0 and f.meshes > 0,
    ("shading", "pixel"): lambda f, first: f.fogged > 0,
    ("edges", "console"): lambda f, first: f.samples == 1,
    ("edges", "smooth"): lambda f, first: f.samples == first.samples,
    ("lines", "console"): lambda f, first: f.line == 1.0,
    ("lines", "thin"): lambda f, first: f.line == 0.5,
    ("sprites", "console"): lambda f, first: f.sharp == 0,
    ("sprites", "sharp"): lambda f, first: f.sharp > 0,
    ("text", "vector"): lambda f, first: f.shapes > 0,
    ("text", "console"): lambda f, first: f.shapes == 0,
    ("widescreen", "off"): lambda f, first: f.width == 320 and f.height == 240,
    ("widescreen", "on"): lambda f, first: f.width > 320,
    ("hud", "edges"): lambda f, first: f.anchored == 1,
    ("hud", "center"): lambda f, first: f.anchored == 0,
    ("model", "replay"): lambda f, first: f.aircraft == 1 and f.sunlit == 0,
    ("model", "remastered"): lambda f, first: f.aircraft == 1 and f.sunlit > 0 and f.lit > 0,
    ("model", "original"): lambda f, first: f.aircraft == 0,
    ("distance", "far"): lambda f, first: f.past_cells > 0 and f.past_faces > 0,
    ("distance", "farther"): lambda f, first: f.past_cells > 0 and f.past_faces > 0,
    ("distance", "console"): lambda f, first: f.past_cells == 0 and f.past_models == 0,
    ("trace", "on"): lambda f, first: f.trace > 0,
    ("trace", "off"): lambda f, first: f.trace == 0,
    ("resample", "console"): lambda f, first: f.resample == 0,
    ("resample", "linear"): lambda f, first: f.resample == 1,
    ("resample", "sinc"): lambda f, first: f.resample == 2,
}


def log_repeats(out):
    """PsyCross's log says what it starts with, not something every frame:
    no line of its, its numbers aside, more than twice in the run."""
    said = {}
    for line in out.splitlines():
        if line.startswith("[Psy-X]"):
            key = re.sub(r"[0-9a-fA-F]{4,}|\d+", "#", line)
            said[key] = said.get(key, 0) + 1
    most = max(said.items(), key=lambda kv: kv[1], default=("", 0))
    check(most[1] <= 2, f"PsyCross's log repeats no line ({most[1]} times: {most[0][:60]})")


def states(text):
    return re.findall(r"state: frame \d+: \w+", text)


def settings_test(work, out):
    lines = out.splitlines()
    frames = []
    changes = []  # (key, value, index of the next frame drawn when saved, when in effect)
    for line in lines:
        m = FRAME.search(line)
        if m:
            frames.append(Frame(m))
            continue
        m = re.search(r"setting: (\w+)=(\w+)( in effect)?$", line)
        if m and not m.group(3):
            changes.append([m.group(1), m.group(2), len(frames), None])
        elif m:
            for c in changes:
                if c[0] == m.group(1) and c[1] == m.group(2) and c[3] is None:
                    c[3] = len(frames)
    check(len(frames) > 600, f"--log settings has the frames drawn ({len(frames)})")
    check(len(changes) == 64, f"every change of the script saved ({len(changes)} of 64)")
    first = next(f for f in frames if f.meshes > 0)
    # the flight's frames each begin with the background's fill (SetDrawEnv's
    # isbg, PsyCross's TILE after the mask setting)
    flight = [f for f in frames if f.meshes > 0]
    check(all(f.fills >= 1 for f in flight),
          f"the flight's frames each filled with the background ({sum(f.fills >= 1 for f in flight)} of {len(flight)})")
    for key, value, saved, effect in changes:
        what = f"{key}={value}"
        step = key in ("framerate", "logic")
        if effect is None:
            check(False, f"{what} in effect")
            continue
        # a frame's settings, or a step's: the call of the game's frame
        # that begins at a whole step (a frame and the one between at most)
        check(effect - saved <= (3 if step else 0),
              f"{what} in effect {effect - saved} frames after it was saved")
        after = frames[effect:effect + 16]
        check(after and all(f.values[key] == value for f in after[:1]), f"{what} drawn with at once")
        if (key, value) in EFFECTS:
            # what the game builds for a frame is drawn at the next
            shown = [EFFECTS[(key, value)](f, first) for f in after[:2]]
            check(any(shown) and all(EFFECTS[(key, value)](f, first) for f in after[2:6]),
                  f"{what} shows in the frames from the next ({shown})")
        # over 12 frames from the third: as many of each of the game's
        # updates' frames at each end
        if key == "framerate" and len(after) > 14:
            a, b = after[2], after[14]
            frames_per = (b.frames - a.frames) / max(1, b.updates - a.updates)
            if after[0].values["logic"] == "console":
                check(frames_per > 1.5 if value == "display" else frames_per == 1,
                      f"{what}: {frames_per:.2f} frames for each update")
        if key == "logic" and len(after) > 14:
            a, b = after[2], after[14]
            steps_per = (b.logic - a.logic) / max(1, b.updates - a.updates)
            check(steps_per > 1.5 if value == "display" else steps_per == 1,
                  f"{what}: {steps_per:.2f} logic steps for each update")
    log_repeats(out)
    cfg = open(os.path.join(work, "prefs", "alphaville.cfg")).read()
    check(all(f"{k}={v}\n" in cfg for k, v in (("vertices", "native"), ("framerate", "console"),
                                                 ("logic", "console"), ("trace", "off"),
                                                 ("resample", "console"), ("distance", "console"),
                                                 ("retarget", "auto"), ("model", "original"), ("text", "console"),
                                                 ("pictures", "console"), ("movies", "console"),
                                                 ("touch", "auto"), ("touchlayout", "right"),
                                                 ("touchsize", "medium"), ("touchopacity", "50"))),
          "alphaville.cfg has the last values")


def menu_test(work, out):
    seq = re.findall(r"alphaville: (note: .*|menu: .*|setting: \w+=\w+)$", out, re.M)
    want = ["setting: dither=off", "note: dither: off", "setting: dither=console", "note: dither: console",
            "menu: opened", "menu: at vertices native", "menu: at textures perspective",
            "menu: at filtering console", "menu: at filtering smooth", "setting: filtering=smooth",
            "menu: closed", "menu: opened", "menu: at vertices native", "menu: closed"]
    check(seq == want, "the keys and the menu: " + "; ".join(seq))
    log_repeats(out)
    cfg = open(os.path.join(work, "prefs", "alphaville.cfg")).read()
    check("filtering=smooth\n" in cfg and "dither=console\n" in cfg, "alphaville.cfg has the menu's change")


def pad_test(work, out):
    seq = re.findall(r"alphaville: (menu: .*|setting: \w+=\w+|pad: the menu's buttons held together|"
                     r"pad: moves about the menu)$", out, re.M)
    print("the controller and the menu: " + "; ".join(seq))
    want = ["pad: the menu's buttons held together", "menu: opened", "pad: moves about the menu",
            "menu: at textures perspective", "menu: at filtering console", "menu: at filtering smooth",
            "setting: filtering=smooth", "menu: closed",
            "menu: opened", "pad: moves about the menu", "menu: closed",
            "menu: opened", "pad: moves about the menu", "menu: closed"]
    at = 0
    for w in want:
        try:
            at = seq.index(w, at) + 1
        except ValueError:
            check(False, f'"{w}" in its order')
            return
    check(seq.count("menu: opened") == 3 and seq.count("menu: closed") == 3,
          "opened and closed three times: the chord and B, the system's Back, the guide button")
    check(seq.count("pad: the menu's buttons held together") == 1, "the chord held once")
    log_repeats(out)
    cfg = open(os.path.join(work, "prefs", "alphaville.cfg")).read()
    check("filtering=smooth\n" in cfg, "alphaville.cfg has the menu's change")


def main():
    work = sys.argv[1] if len(sys.argv) == 2 else sys.argv[2]
    mode = sys.argv[1] if len(sys.argv) > 2 else ""
    menu = mode in ("menu", "pad")
    out = open(os.path.join(work, "output.txt")).read()
    if mode == "pad":
        pad_test(work, out)
    elif menu:
        menu_test(work, out)
    else:
        settings_test(work, out)

    # The game the same as without the changes (and the menu's throttle).
    state = states(out)
    base = states(open(os.path.join(work, "baseline.txt")).read())
    check(len(state) >= (8 if menu else 20) and state == base,
          f"the game's state the same as without the changes ({len(state)} digests)")

    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

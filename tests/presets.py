#!/usr/bin/env python3
"""Checks the settings' presets (src/platform/settings.c, src/game/config.c,
docs/settings.md), from --log settings, the frame report and the files the
game wrote.

The presets-fresh test: mission 1's flight on a new install, without an
alphaville.cfg (FRESH in tests/run.cmake). Every frame is drawn with the
modern preset's values, the preset row says modern, the frame report
(a line a second of the clock, at least one in its 40 s under --fast) says
so too, and alphaville.cfg and controls.cfg are written with preset modern.

The presets-switch test: the same flight from a new install, the console
preset chosen at 4 s and dithering changed at 7 s
(tests/scripts/presets.txt). The console's values are saved at once and
in effect at the next frame (framerate at the next step of the game's),
the preset row says console, and controls.cfg's preset is the original;
after dithering's change the row says custom, and alphaville.cfg has
preset=custom with the console's values but dithering's.

The presets-old test: an alphaville.cfg as 0.7 wrote it, with its older
names and no preset line. Every frame has its values, the defaults before
1.0 where it had no line, and the preset row says custom; the file is
written back under the new names with preset=custom.

The presets-1.0 tests: an alphaville.cfg as 1.0 wrote it, whose
mipmapping was 16, 8 or off. console: the console preset's lines with
mipmapping=off (1.0's off was the game's own far textures): every frame
has the console preset's values, mipmapping=console, and the preset row
says console; the file is written back so. 8: the modern preset's lines
with mipmapping=8 (the far copies' bits): every frame has the modern
preset's values, mipmapping=on, and the preset row says modern.

    tests/presets.py fresh|switch|old|1.0-console|1.0-8 WORK
"""

import os
import re
import sys

MODERN = dict(vertices="native", perspective="on", bilinear="off", mipmapping="on", depthbuffer="on",
              pixellighting="on", msaa="on", dithering="off", thinlines="on", sharpbilinear="on",
              pictures="scale2x", text="scale2x", movies="bicubic", widescreen="on", hud="edges",
              model="original", framerate="deltatime", drawdistance="far", retarget="manual", resample="gaussian")
CONSOLE = dict(vertices="console", perspective="off", bilinear="off", mipmapping="console", depthbuffer="off",
               pixellighting="off", msaa="off", dithering="on", thinlines="off", sharpbilinear="off",
               pictures="nearest", text="nearest", movies="nearest", widescreen="off", hud="center",
               model="original", framerate="console", drawdistance="console", retarget="original",
               resample="gaussian")
# tests/CMakeLists.txt's presets-old file: its lines by their new names, and
# the defaults before 1.0 where it has none
OLD = dict(MODERN, perspective="on", dithering="off", drawdistance="far", framerate="deltatime",
           pictures="bilinear", msaa="off", hud="edges", mipmapping="on", text="nearest", movies="nearest",
           retarget="original")

FRAME = re.compile(r"alphaville: settings: frame (\d+) at ([\d.]+) s: (.*?); ")
REPORT = re.compile(r"alphaville: frame report: \d+x\d+(?: drawn at \d+x\d+)?, (.*?); ")

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def frames(out):
    """(seconds, values) of each frame drawn."""
    return [(float(m.group(2)), dict(kv.split("=", 1) for kv in m.group(3).split())) for m in FRAME.finditer(out)]


def has(values, want):
    """The keys of want whose values differ, as "key=value (want)"."""
    return [f"{k}={values.get(k)} ({v})" for k, v in want.items() if values.get(k) != v]


def read(work, *path):
    p = os.path.join(work, *path)
    return open(p).read() if os.path.exists(p) else ""


def cfg_lines(work):
    return read(work, "prefs", "alphaville.cfg").split("\n")


def fresh(work, out):
    drawn = frames(out)
    check(len(drawn) > 100, f"--log settings has the frames drawn ({len(drawn)})")
    off = [(t, has(v, dict(MODERN, preset="modern"))) for t, v in drawn]
    off = [x for x in off if x[1]]
    check(not off, f"every frame drawn with the modern preset's values ({off[:1]})")
    reports = [dict(kv.split("=", 1) for kv in m.group(1).split()) for m in REPORT.finditer(out)]
    check(len(reports) >= 1 and all(r.get("preset") == "modern" and not has(r, {k: MODERN[k] for k in r if k in MODERN})
                                    for r in reports),
          f"the frame report says modern and its values ({reports[:1]})")
    lines = cfg_lines(work)
    check("preset=modern" in lines, "alphaville.cfg written with preset=modern")
    check("preset = modern" in read(work, "prefs", "controls.cfg").split("\n"), "controls.cfg's preset modern")


def switch(work, out):
    drawn = frames(out)
    check(len(drawn) > 100, f"--log settings has the frames drawn ({len(drawn)})")
    before = [v for t, v in drawn if t < 4]
    check(before and not has(before[-1], dict(MODERN, preset="modern")), "modern before the change")
    said = re.findall(r"alphaville: setting: (\w+)=(\w+)$", out, re.M)
    changed = {k: v for k, v in said[:-1]}
    check(said[:1] == [("preset", "console")], f"the preset saved first ({said[:1]})")
    want = {k: v for k, v in CONSOLE.items() if MODERN[k] != v}
    check(not has(changed, want) and len(said) == 1 + len(want) + 1,
          f"each of the console's values that differ saved once, then dithering ({len(said)} changes)")
    # in effect by a frame or two after (framerate at the step of the game's)
    console = [v for t, v in drawn if 4.2 <= t < 7]
    check(console and all(not has(v, dict(CONSOLE, preset="console")) for v in console),
          f"the frames after drawn with the console's values ({has(console[0], CONSOLE) if console else 'none'})")
    custom = [v for t, v in drawn if t >= 7.2]
    check(custom and all(v.get("preset") == "custom" and v.get("dithering") == "off" for v in custom),
          "custom once dithering is changed")
    lines = cfg_lines(work)
    # a setting without a line has its default, modern's
    saved = dict(MODERN, **dict(l.split("=", 1) for l in lines if "=" in l))
    check("preset=custom" in lines and "dithering=off" in lines and not has(saved, dict(CONSOLE, dithering="off")),
          "alphaville.cfg has preset=custom, the console's values and dithering's")
    check("controls: preset = original" in out and
          "preset = original" in read(work, "prefs", "controls.cfg").split("\n"),
          "controls.cfg's preset the original")


def old(work, out):
    drawn = frames(out)
    check(len(drawn) > 100, f"--log settings has the frames drawn ({len(drawn)})")
    off = [has(v, dict(OLD, preset="custom")) for t, v in drawn]
    off = [x for x in off if x]
    check(not off, f"every frame drawn with the file's values, preset custom ({off[:1]})")
    check("alphaville.cfg from before presets" in out, "said to be an older file")
    lines = cfg_lines(work)
    values = dict(l.split("=", 1) for l in lines if "=" in l)
    # its own lines and the defaults before 1.0, no others
    kept = ("perspective", "dithering", "drawdistance", "framerate", "pictures", "msaa", "hud", "mipmapping",
            "text", "movies", "retarget")
    check(values.get("preset") == "custom" and not has(values, {k: OLD[k] for k in kept}),
          f"alphaville.cfg written back with preset=custom and its values ({lines})")
    check(not any(l.split("=")[0] in ("textures", "dither", "distance", "logic", "edges", "far", "farbits")
                  for l in lines), "under the new names")


def v10(work, out, preset, name):
    drawn = frames(out)
    check(len(drawn) > 100, f"--log settings has the frames drawn ({len(drawn)})")
    off = [has(v, dict(preset, preset=name)) for t, v in drawn]
    off = [x for x in off if x]
    check(not off, f"every frame drawn with the {name} preset's values, mipmapping={preset['mipmapping']} ({off[:1]})")
    lines = cfg_lines(work)
    check(f"preset={name}" in lines and f"mipmapping={preset['mipmapping']}" in lines,
          f"alphaville.cfg written back with preset={name} and mipmapping={preset['mipmapping']} ({lines})")


def main():
    mode, work = sys.argv[1], sys.argv[2]
    out = read(work, "output.txt")
    {"fresh": fresh, "switch": switch, "old": old, "1.0-console": lambda w, o: v10(w, o, CONSOLE, "console"),
     "1.0-8": lambda w, o: v10(w, o, MODERN, "modern")}[mode](work, out)
    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

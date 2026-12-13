#!/usr/bin/env python3
"""Checks model=remastered (docs/models.md): the player's whole model lit
by the sun, on normals worked out from its faces as the game runs.

A flight flown twice by one script, with model=remastered and with
model=replay (the baseline: the same whole model with the game's fixed
shades), both with --log state,settings. Named "look", the look test's
flight, which looks about from behind the aircraft; named "replay", 25
seconds of mission 1 flown shooting (tests/scripts/combat.txt), won, and
its replay, whose cameras see the aircraft from close by and from past
1000 units, where the game changes to its middle model.

  - the setting only draws: the game's state, by its digests, is the
    baseline's;
  - the same faces are drawn: each frame has as many meshes as the
    baseline's frame (the light changes a face's colours, not the face);
    in the replay, as many or more: seen from far, the near model is
    drawn for the middle or the far one, which have fewer faces, and the
    run counts those draws;
  - where the whole model is drawn near (behind the aircraft in the look
    test's flight, in the replay's close views), its faces are lit:
    between FEW and MOST a frame (the model's faces that face the camera),
    and with shading=pixel their corners are given normals, three or four
    a face; in the baseline none, ever;
  - no frame has lit faces without the whole model near, and the look
    test's frames from the cockpit have none;
  - a lit corner's colour, by the light's formula at the corner's normal,
    is within NEAR of the coprocessor's.

    tests/model_remastered.py look|replay WORK
"""

import os
import re
import statistics
import sys

FEW = 20     # faces a frame: a model seen edge-on still shows some
MOST = 512   # the table of a model's faces (flt_main_models.inc)
NEAR = 1.5   # of 255; 1.01: the normals are rounded to 4096ths
FRAME = re.compile(r"settings: frame (\d+) at ([\d.]+) s: .*?; meshes (\d+) .*? aircraft whole (\d) .*?"
                   r"; sunlit (\d+) lit corners (\d+)")

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def read(path):
    text = open(path).read()
    return {
        "text": text,
        "frames": [tuple(int(x) if "." not in x else float(x) for x in m.groups()) for m in FRAME.finditer(text)],
        "states": re.findall(r"state: frame \d+: \w+", text),
        "summary": re.search(r"model=remastered: (\d+) faces of the whole model lit by the sun, the near model "
                             r"drawn (\d+) times", text),
        "corner": re.search(r"a corner's colour ([\d.]+) at most from the coprocessor's", text),
    }


def main():
    which, work = sys.argv[1], sys.argv[2]
    lit = read(os.path.join(work, "output.txt"))
    base = read(os.path.join(work, "baseline.txt"))

    check(len(lit["states"]) >= 8 and lit["states"] == base["states"],
          f"the game's state the same as with model=replay ({len(lit['states'])} digests)")
    check(len(lit["frames"]) > 300 and len(lit["frames"]) == len(base["frames"]),
          f"the frames logged ({len(lit['frames'])}, {len(base['frames'])} with model=replay)")
    if failures:
        sys.exit(1)

    same = sum(a[2] == b[2] for a, b in zip(lit["frames"], base["frames"]))
    more = sum(a[2] > b[2] for a, b in zip(lit["frames"], base["frames"]))
    nearer = int(lit["summary"].group(2)) if lit["summary"] else -1
    if which == "look":
        check(same == len(lit["frames"]) and nearer == 0,
              f"the same meshes a frame as with model=replay ({same} of {len(lit['frames'])})")
    else:
        check(same + more == len(lit["frames"]) and more > 0 and nearer > 0,
              f"the meshes a frame those of model=replay ({same} frames) or more ({more}): the near model drawn "
              f"{nearer} times for the middle or the far one")
    check(all(f[4] == 0 and f[5] == 0 for f in base["frames"]) and base["summary"]
          and base["summary"].group(1) == "0" and base["summary"].group(2) == "0",
          "model=replay: no face lit by the sun, no model drawn for another")

    sunlit = [f for f in lit["frames"] if f[4] > 0]
    faces = [f[4] for f in sunlit]
    check(len(sunlit) > 100 and FEW <= min(faces) and max(faces) <= MOST,
          f"the whole model's faces lit in {len(sunlit)} frames: {min(faces) if faces else 0} to "
          f"{max(faces) if faces else 0} a frame, a median of {statistics.median(faces) if faces else 0:.0f}")
    check(all(3 * f[4] <= f[5] <= 4 * f[4] for f in sunlit),
          "each lit face's corners given their normals (shading=pixel)")
    total = sum(f[4] for f in lit["frames"])
    check(lit["summary"] is not None and int(lit["summary"].group(1)) >= total > 0,
          f"over the run {lit['summary'].group(1) if lit['summary'] else '?'} faces lit ({total} in the frames logged)")
    if which == "look":
        whole = [f for f in lit["frames"] if f[3] == 1]
        check(len(whole) > 200 and all(f[4] > 0 for f in whole),
              f"behind the aircraft, its whole model, lit in every frame ({len(whole)})")
        check(all(f[3] == 1 for f in sunlit), "no face lit from the cockpit")
    corner = lit["corner"]
    check(corner is not None and float(corner.group(1)) <= NEAR,
          f"a lit corner's colour within {NEAR} of the coprocessor's ({corner.group(1) if corner else '?'})")

    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

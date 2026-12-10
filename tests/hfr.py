#!/usr/bin/env python3
"""Checks the frames drawn between the game's (docs/refresh-rate.md) in a
flight flown by tests/scripts/look.txt (the hfr test) or combat.txt
(hfr-combat) with --draws 3: three frames drawn
for each of the game's updates, and the game's state, as --log state
prints it, and its camera at each update, as --log camera does, the same as
in the run with one frame for each (the baseline); and the camera the
frames are drawn from (--log drawn) moving evenly: an update's frame at
share 0, those between at a third and two thirds, and between two
updates, unless the view cut, each frame a third of the way, never the
same place twice while the camera moves; the other aircraft, the
missiles and the gun's rounds placed between, nearly all (--quit counts
them); and the HUD's target boxes and ladder moving as evenly as the
world; a box where it is drawn, between the console's pixels (its place
with its part of a pixel, the log's boxat), on the line through the frames
before and after to BOX_BEND of a pixel for nine in ten frames, where its
whole pixel alone is half a pixel off it. tests/CMakeLists.txt, the hfr
tests.

    tests/hfr.py WORK
"""

import math
import os
import re
import sys

STATE = re.compile(r"state: frame (\d+): ([0-9a-f]{8})")
CAMERA = re.compile(r"camera: [\d.]+ s: (frame \d+: .*)")
DRAWN = re.compile(r"drawn: frame (\d+): (update|between) share (\d+) camera (-?\d+) (-?\d+) (-?\d+) "
                   r"forward (-?\d+) (-?\d+) (-?\d+)")
THINGS = re.compile(r"develop: (\d+) things placed between, (\d+) drawn where they are")
FRAMES = re.compile(r"develop: (\d+) frames drawn for (\d+) of the flight's;")


def read(path):
    text = open(path, errors="replace").read()
    frames = FRAMES.search(text)
    return (STATE.findall(text), CAMERA.findall(text),
            (int(frames.group(1)), int(frames.group(2))) if frames else None)


def motion(text):
    """The rules for the frames drawn, as failures."""
    frames = [(int(m.group(1)), m.group(2), int(m.group(3)), tuple(int(x) for x in m.groups()[3:6]),
               tuple(int(x) for x in m.groups()[6:9])) for m in DRAWN.finditer(text)]
    failures = []
    if len(frames) < 1800:
        return [f"{len(frames)} frames drawn logged, too few (--log drawn)"]
    shares = [(f[1], f[2]) for f in frames[:30]]
    want = [("update", 0), ("between", 1365), ("between", 2730)]
    if any(s != want[i % 3] for i, s in enumerate(shares)):
        failures.append(f"the frames' shares are {shares[:6]}, not 0, 1365, 2730 for each update")
    even = cuts = 0
    for k in range(0, len(frames) - 3, 3):
        a, b = frames[k], frames[k + 3]
        if a[1] != "update" or b[1] != "update":
            failures.append(f"frame {a[0]}: the frames are not three for each update")
            break
        whole = math.dist(a[3], b[3])
        steps = [math.dist(frames[k + j][3], frames[k + j + 1][3]) for j in range(3)]
        if whole < 1000:
            continue
        if all(abs(s - whole / 3) <= whole / 6 for s in steps):
            even += 1
        elif steps[2] > 2 * whole / 3 or steps[2] > 2 * max(steps[0], steps[1], 1):
            cuts += 1  # the view cut: the newest drawn at the next update's frame
        else:
            failures.append(f"frame {a[0]}: the camera moved {round(whole)} in steps of "
                            f"{[round(s) for s in steps]}, not a third each")
    if cuts > 12:
        failures.append(f"{cuts} cuts in the camera's motion, more than the look makes")
    print(f"hfr: the camera moved evenly over {even} updates, cut at {cuts}")
    return failures + hud(text) + turned(text)


TURNED = re.compile(r"drawn: frame \d+: (update|between) share \d+ .* turned (\d)")


def turned(text):
    """The look's rule: the aircraft behind the camera is drawn in the
    turned view on the frames between an update's as on the update's own
    (they were drawn as if the view were not turned)."""
    failures = []
    update, frames, turns = None, 0, 0
    for m in TURNED.finditer(text):
        if m.group(1) == "update":
            update = m.group(2)
            frames += 1
            turns += update == "1"
        elif update is not None and m.group(2) != update and not failures:
            failures.append("the aircraft behind the camera was drawn turned on an update's frame "
                            "and not on the frames between, or the other way")
    print(f"hfr: the aircraft drawn turned in {turns} of {frames} updates, the frames between alike")
    return failures


HUD = re.compile(r"drawn: frame \d+: (update|between) share \d+ .* box (-?\d+) (-?\d+) (-?\d+) "
                 r"hud (-?\d+) (-?\d+) (-?\d+)")


BOX_AT = re.compile(r"drawn: frame \d+: (?:update|between) share \d+ .* box (-?\d+) (-?\d+) (-?\d+) "
                    r".* boxat (-?[\d.]+) (-?[\d.]+)")
BOX_BEND = 0.15  # in the console's pixels; 0.04 measured


def boxes(text):
    """The first target box's place as it is drawn, frame by frame while it
    is the same target's and moves under 8 pixels in two frames: how far
    from halfway between the frames before and after."""
    frames = [(int(m.group(1)), int(m.group(2)), int(m.group(3)), float(m.group(4)), float(m.group(5)))
              for m in BOX_AT.finditer(text)]
    whole, drawn = [], []
    for a, b, c in zip(frames, frames[1:], frames[2:]):
        if not (a[0] == b[0] == c[0] >= 0) or max(abs(a[1] - c[1]), abs(a[2] - c[2])) > 8:
            continue
        whole.append(max(abs(b[1] - (a[1] + c[1]) / 2), abs(b[2] - (a[2] + c[2]) / 2)))
        drawn.append(max(abs(b[3] - (a[3] + c[3]) / 2), abs(b[4] - (a[4] + c[4]) / 2)))
    if len(drawn) < 300:
        return [f"a target box followed in {len(drawn)} frames, too few to tell"]
    whole.sort()
    drawn.sort()
    p90, p90_whole = drawn[len(drawn) * 9 // 10], whole[len(whole) * 9 // 10]
    print(f"hud: a target box in {len(drawn)} frames: nine in ten bend {p90:.2f} of a pixel or less "
          f"where they are drawn, {p90_whole:.2f} at their whole pixels")
    if p90 > BOX_BEND:
        return [f"the target boxes bend by up to {p90:.2f} of a pixel in nine frames of ten, more than {BOX_BEND}"]
    return []


def hud(text):
    """The HUD's rules: its first target box (while the same target's) and
    the heading and roll its ladder shows move a third of the way each
    frame between two updates, as the world does; a box may jump where the
    view cuts."""
    frames = [(m.group(1),) + tuple(int(x) for x in m.groups()[1:]) for m in HUD.finditer(text)]
    failures = []
    even = {"box": 0, "heading": 0, "roll": 0}
    uneven = {"box": [], "heading": [], "roll": []}

    def turn(d):
        return ((d + 2048) & 4095) - 2048

    def rule(name, whole, steps, at):
        if all(abs(s - whole / 3) <= whole / 6 + 1 for s in steps):
            even[name] += 1
        else:
            uneven[name].append(f"frame {at}: {whole} in steps of {steps}")

    for k in range(0, len(frames) - 3, 3):
        seg = frames[k:k + 4]
        if seg[0][0] != "update" or seg[3][0] != "update":
            break
        if all(s[1] == seg[0][1] and s[1] >= 0 for s in seg):
            whole = abs(seg[3][2] - seg[0][2]) + abs(seg[3][3] - seg[0][3])
            if whole >= 6:
                rule("box", whole, [abs(seg[j + 1][2] - seg[j][2]) + abs(seg[j + 1][3] - seg[j][3])
                                    for j in range(3)], k)
        for name, i in (("heading", 4), ("roll", 6)):
            whole = abs(turn(seg[3][i] - seg[0][i]))
            if 6 <= whole < 1024:
                rule(name, whole, [abs(turn(seg[j + 1][i] - seg[j][i])) for j in range(3)], k)
    print(f"hud: moved evenly: {even}; not: { {n: len(u) for n, u in uneven.items()} }")
    if uneven["heading"] or uneven["roll"]:
        failures.append("the HUD's ladder moved unevenly: " + "; ".join(uneven["heading"][:2] + uneven["roll"][:2]))
    if len(uneven["box"]) > max(2, even["box"] // 20):
        failures.append("the target boxes moved unevenly: " + "; ".join(uneven["box"][:3]))
    if even["heading"] + even["roll"] < 20:
        failures.append(f"the HUD's ladder turned in {even['heading'] + even['roll']} updates, too few to tell")
    return failures + boxes(text)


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

    text = open(os.path.join(work, "output.txt"), errors="replace").read()
    failures += motion(text)
    things = THINGS.search(text)
    if not things:
        failures.append("no count of the things placed between (--quit prints it)")
    else:
        between, newest = int(things.group(1)), int(things.group(2))
        print(f"hfr: {between} things placed between, {newest} drawn where they are")
        if between < 10000 or newest * 20 > between:
            failures.append(f"{between} things placed between and {newest} where they are: "
                            "too few between")

    for f in failures:
        print("hfr: " + f)
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()

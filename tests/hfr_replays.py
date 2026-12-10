#!/usr/bin/env python3
"""Checks the frames drawn between the game's in a recording played back
(docs/refresh-rate.md, step 6): the replay after mission 1's flight, won
five seconds in (the hfr-replay test), or the title's demo (hfr-demo), with
--draws 4. Four frames drawn for each of the game's updates; the game's
state, as --log state prints it (the replay's own included: the recorded
frame, the view, the loops), and its camera at each update, as --log camera
does, the same as in the run with one frame for each (the baseline); and,
from the frames drawn (--log drawn) once the recording plays, the camera,
the player and the first other actor that moves placed between the
recorded frames: an update's frame at share 0, those between at a quarter,
a half and three quarters, each a quarter of the way to the next update's,
not standing still for four frames and then jumping, but where the
recording cuts (its start, its loop, a change of the replay's view). The
things of the recording's frames found in the frame before and placed
between, nearly all (--quit counts them). tests/CMakeLists.txt.

    tests/hfr_replays.py replay|demo WORK
"""

import math
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hfr  # noqa: E402

DRAWN = re.compile(r"drawn: frame (\d+): (update|between) share (\d+) camera (-?\d+) (-?\d+) (-?\d+) "
                   r"forward -?\d+ -?\d+ -?\d+ player (-?\d+) (-?\d+) (-?\d+) .* "
                   r"actor (\d+) (-?\d+) (-?\d+) (-?\d+)")
STARTS = {"replay": re.compile(r"develop: [\d.]+ s: mission \d+ replays"),
          "demo": re.compile(r"develop: [\d.]+ s: the demo plays")}
RECORDED = re.compile(r"in recordings (\d+) and (\d+)")
DRAWS = 4
CUTS = 8  # the recording's loops and the views' changes in the run, at most


def placed(frames, name, pick):
    """How many updates the thing pick gives (None for none) moved evenly
    between, and the failures: an update whose frames between did not move
    it a quarter of the way each, beyond CUTS such (the cuts)."""
    even, cuts, failures = 0, [], []
    for k in range(0, len(frames) - DRAWS, DRAWS):
        seg = frames[k:k + DRAWS + 1]
        if seg[0]["kind"] != "update" or seg[DRAWS]["kind"] != "update":
            return 0, [f"frame {seg[0]['frame']}: the frames are not {DRAWS} for each update"]
        places = [pick(f, seg) for f in seg]
        if None in places:
            continue
        whole = math.dist(places[0], places[DRAWS])
        if whole < 1000:
            continue
        steps = [math.dist(places[j], places[j + 1]) for j in range(DRAWS)]
        if all(abs(s - whole / DRAWS) <= whole / (2 * DRAWS) for s in steps):
            even += 1
        else:
            cuts.append(f"frame {seg[0]['frame']}: {round(whole)} in steps of {[round(s) for s in steps]}")
    print(f"hfr-replays: the {name} moved evenly over {even} updates, cut at {len(cuts)}")
    if len(cuts) > CUTS:
        failures.append(f"the {name} moved unevenly at {len(cuts)} updates, more than the cuts: "
                        + "; ".join(cuts[:3]))
    return even, failures


def main():
    what, work = sys.argv[1], sys.argv[2]
    states, cameras, frames = hfr.read(os.path.join(work, "output.txt"))
    base_states, base_cameras, _ = hfr.read(os.path.join(work, "baseline.txt"))
    text = open(os.path.join(work, "output.txt"), errors="replace").read()
    failures = []

    if not frames or frames[0] != DRAWS * frames[1]:
        failures.append(f"{frames} frames drawn for the updates, not {DRAWS} for each")
    if len(states) < 10:
        failures.append(f"{len(states)} states logged, too few (--log state)")
    elif states != base_states:
        first = next((a, b) for a, b in zip(states + [None] * 99, base_states + [None] * 99) if a != b)
        failures.append(f"the state differs from the baseline's: {first[0]} against {first[1]}")
    if len(cameras) < 300 or cameras != base_cameras:
        failures.append(f"{len(cameras)} camera lines, too few or not the baseline's "
                        f"{len(base_cameras)}")
    print(f"hfr-replays: {len(states)} states and {len(cameras)} camera lines against the baseline's "
          f"{len(base_states)} and {len(base_cameras)}")

    start = STARTS[what].search(text)
    if not start:
        failures.append(f"the {what} does not play")
        start_at = len(text)
    else:
        start_at = start.end()
    drawn = [{"frame": int(m.group(1)), "kind": m.group(2), "share": int(m.group(3)),
              "camera": tuple(int(x) for x in m.groups()[3:6]),
              "player": tuple(int(x) for x in m.groups()[6:9]),
              "actor": int(m.group(10)), "at": tuple(int(x) for x in m.groups()[10:13])}
             for m in DRAWN.finditer(text, start_at)]
    # from the recording's first update's frame
    while drawn and drawn[0]["kind"] != "update":
        drawn.pop(0)
    if len(drawn) < 1200:
        failures.append(f"{len(drawn)} frames drawn in the {what}, too few (--log drawn)")
    shares = [f["share"] for f in drawn[:DRAWS * 4]]
    if shares != [0, 1024, 2048, 3072] * 4:
        failures.append(f"the frames' shares are {shares[:8]}, not 0, 1024, 2048, 3072 for each update")

    cam, f1 = placed(drawn, "camera", lambda f, seg: f["camera"])
    plr, f2 = placed(drawn, "player", lambda f, seg: f["player"])
    failures += f1 + f2
    if cam < 300 or plr < 300:
        failures.append(f"the camera moved evenly over {cam} updates and the player over {plr}: too few")
    if what == "replay":
        # the same actor's slot at both updates and those between
        def actor(f, seg):
            return f["at"] if f["actor"] and len({g["actor"] for g in seg}) == 1 else None
        act, f3 = placed(drawn, "first other actor that moves", actor)
        failures += f3
        if act < 300:
            failures.append(f"the other actor moved evenly over {act} updates, too few")

    recorded = RECORDED.search(text)
    if not recorded:
        failures.append("no count of the things placed between in recordings (--quit prints it)")
    else:
        between, newest = int(recorded.group(1)), int(recorded.group(2))
        print(f"hfr-replays: in the recording, {between} things placed between, {newest} drawn "
              "where they are")
        if between < 2000 or newest * 20 > between:
            failures.append(f"{between} things placed between and {newest} where they are: too few "
                            "between")

    for f in failures:
        print("hfr-replays: " + f)
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()

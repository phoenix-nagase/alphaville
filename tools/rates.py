#!/usr/bin/env python3
"""Every mission at every rate (docs/testing.md, "Every mission at every
rate"): flies the first seconds of each mission's flight, shooting
(tests/scripts/combat.txt), with the console's logic and with logic steps
of 1, a half, 5/24 and a quarter, the scripts' lines at the game's steps
(--pad-steps), checks each against the console's logic by tests/rates.py
(the gate, the frames at the logic's time, the smoothness and the bounds),
and prints the table docs/testing.md keeps.

    tools/rates.py ALPHAVILLE DISC [--missions 1,2,...] [--rates 1,1/2,5/24,1/4]
                   [--seconds 16] [--jobs 6] [--work DIR]

ALPHAVILLE is a development build's executable. Each run's files stay in
WORK (rates-work in the current folder by default). The tests' rates-N run
one rate for each mission (tests/CMakeLists.txt); this runs them all,
some four minutes on an Apple M1 with six jobs.
"""

import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tests"))
import rates  # noqa: E402

MISSIONS = [n for n in range(1, 34) if n not in (14, 18, 20)]


def run(exe, disc, folder, args, out):
    os.makedirs(folder, exist_ok=True)
    env = dict(os.environ, ALPHAVILLE_PREFS=os.path.join(folder, "prefs" if out == "output.txt" else "baseline-prefs"))
    with open(os.path.join(folder, out), "w") as f:
        r = subprocess.run([exe, "--fast", "--disc", disc] + args, stdout=f, stderr=subprocess.STDOUT, env=env)
    return r.returncode


def flight(mission, seconds, fine):
    return ["--mission", str(mission), "--fly", "--quit", str(seconds), "--script",
            os.path.join(HERE, "..", "tests", "scripts", "combat.txt"), "--log", "others,state",
            "--trace-fine", fine]


def main():
    p = argparse.ArgumentParser()
    p.add_argument("alphaville")
    p.add_argument("disc")
    p.add_argument("--missions", default=",".join(map(str, MISSIONS)))
    p.add_argument("--rates", default="1,1/2,5/24,1/4")
    p.add_argument("--seconds", type=int, default=16)
    p.add_argument("--jobs", type=int, default=6)
    p.add_argument("--work", default="rates-work")
    a = p.parse_args()
    exe, disc, work = os.path.abspath(a.alphaville), os.path.abspath(a.disc), os.path.abspath(a.work)
    missions = [int(m) for m in a.missions.split(",")]
    steps = a.rates.split(",")

    def one(mission, dt):
        folder = os.path.join(work, f"{mission}-{dt.replace('/', '_')}")
        base = os.path.join(work, f"{mission}-console")
        rc = run(exe, disc, folder, flight(mission, a.seconds, os.path.join(folder, "fine.txt")) +
                 ["--logic-dt", dt, "--pad-steps"], "output.txt")
        for name, to in (("output.txt", "baseline.txt"), ("fine.txt", "fine-baseline.txt")):
            with open(os.path.join(base, name), errors="replace") as f, open(os.path.join(folder, to), "w") as g:
                g.write(f.read())
        if rc != 0:
            return mission, dt, [f"the game ended with {rc}"], {}
        failures, measured = rates.check(Fraction(dt), folder, say=lambda s: None)
        return mission, dt, failures, measured

    with ThreadPoolExecutor(a.jobs) as pool:
        list(pool.map(lambda m: run(exe, disc, os.path.join(work, f"{m}-console"),
                                    flight(m, a.seconds, os.path.join(work, f"{m}-console", "fine.txt")),
                                    "output.txt"), missions))
        results = list(pool.map(lambda md: one(*md), [(m, dt) for m in missions for dt in steps]))

    print("| Mission | Steps | Passes | Frames | Most move of a frame, of its share (camera, player, "
          "actor, turn) | Actors at whole times off (within the change of their move) | Attitudes off | "
          "Things arrived (off) |")
    print("|---|---|---|---|---|---|---|---|")
    bad = 0
    for mission, dt, failures, m in results:
        bad += bool(failures)
        f = m.get("fine", {})
        worst = m.get("worst")
        move = ", ".join(f"{worst[k]:.2f}" for k in ("camera", "player", "actor", "turn")) if worst else "-"
        whole = (f"{m['places_off']} of {m['places']} ({m['places_changed']})" if "places" in m else "-")
        turn = f"{m['turn_off']:.0f}" if "turn_off" in m else "-"
        landed, off = f.get("landed", {}), f.get("off", {})
        things = sum(v for k, v in landed.items() if k != "actor")
        things_off = sum(v for k, v in off.items() if k != "actor")
        gate = "no: " + failures[0][:60] if failures else "yes"
        print(f"| {mission} | {dt} | {gate} | {m.get('frames', '-')} | {move} | {whole} | {turn} | "
              f"{things} ({things_off}) |")
    print(f"\n{len(results) - bad} of {len(results)} flights pass")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())

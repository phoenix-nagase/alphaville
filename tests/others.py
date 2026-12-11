#!/usr/bin/env python3
"""Checks the other actors, the views after a mission and a crash on the
logic's clock (docs/architecture.md, "The other actors on the clock" and
"The views after the flight"): a flight with logic steps of N/D against the
same flight with the console's logic (the baseline), by --log others and
--log state.

- The gate: the game is the console's. Its state (--log state) and the
  camera, the player's aircraft and every other actor drawn as each game
  step leaves them ("step" lines) are the baseline's, at every game step
  of every phase of the flight; with steps shorter than the game's this
  holds as the scripts' lines are applied at the game's steps
  (--pad-steps), where the player's aircraft is the console's too
  (tests/player.py holds it to its bounds otherwise).
- The picture at the logic's time: with steps shorter than the game's,
  every frame whose poses are placed shows the time the logic has come to,
  in every phase of the flight (the player flying, the mission won and
  the view circling the aircraft, the landing, the crash): never a game
  step behind, and so never a step back when the player's aircraft leaves
  the clock. A frame of the newest poses (a cut of the view) shows the
  last whole time.
- Smooth: from one frame to the next each thing drawn (the camera, the
  player's aircraft while drawn, each other actor) moves no more than
  SHARE times the logic step's part of the most a game step moved it
  around then (in the "step" lines), plus SLACK, and turns no more than
  that and the most its turn changed from one game step to the next (a
  catch given back); and no frame's move is past SPIKE times the frames'
  on either side: nothing stands and then catches up a game step at
  once. The camera's cuts (a frame that does not place it) and the
  game's own cuts (a move of CUT or more in a step) are left out, and so
  is a thing's start from rest or its stop at a whole time against the
  frame on the other side of it: the game's step decides it there, and
  the logic gives it back over the game step that follows.
- Bounds: at a whole time the frame draws the player's aircraft and the
  camera where the game's step put them, or, placed ahead of the last
  poses (the views after the flight, the landing, the crash), where they
  were heading, off it by no more than the change of the step's move;
  each other actor's place there within ROUND (the shares of the move,
  rounded) and what its step's move changed by from the step before's
  (a unit that speeds up: the logic went on by the step before's), but
  for ACTORS_OFF of them (a move of the game's other than by its velocity
  or the step before's), its attitude within ACTOR_TURN
  of the record (the turn of the step before went on; the step's own is
  the decision of the game's step at that time), what it was off given
  back over the game step that follows.

tests/CMakeLists.txt, the others tests.

    tests/others.py N/D [replay] WORK

With `replay`, the same of the replay after a mission and the title's demo
(--log replay): there every frame is drawn between the recorded frame the
last game step loaded and the next, read ahead, at the logic's time.
"""

import math
import os
import re
import sys
from fractions import Fraction

LINE = (r"{kind}: (step|frame) (\d+) logic ([\d.]+) shows ([-\d.]+) phase (\w+) how (\d+) "
        r"camera (-?\d+) (-?\d+) (-?\d+) forward (-?\d+) (-?\d+) (-?\d+) "
        r"player (-?\d+) (-?\d+) (-?\d+) (-?\d+) (-?\d+) (-?\d+) actors(.*)")
STATE = re.compile(r"state: frame (\d+): ([0-9a-f]{8})")

SHARE = 2.2        # of the logic step's part of a game step's move: a catch gives back up to as much again
SPIKE = 2.5        # a frame's move against the frames' on either side
CUT = 0x400000     # a move of the game's in a step this far is a cut (flt_main.c, POSE_CUT)
SLACK = 96         # in the game's units (4096 of them a unit of the world)
SLACK_TURN = 3     # in angle units (4096 a turn)
ACTOR_TURN = 40    # tests/fine.py's
ACTORS_OFF = 0.02  # tests/fine.py's
ROUND = 2          # the shares of a game step's move, rounded
NEAR = 1e-3        # of a game step
WHOLE_NEAR = 5e-5  # of a game step, a whole time with the display's steps
WHOLE_DISPLAY = 0  # whole times to tell by with the display's steps: a display whose rate varies seldom comes to one

PLACED, CAMERA, SHOWN, AHEAD, DRAWN, PAUSED, RECORDED = 1, 2, 4, 8, 16, 32, 64


def turn(a, b):
    return (b - a + 2048) % 4096 - 2048


def parse(text, kind="others"):
    out = []
    for m in re.finditer(LINE.replace("{kind}", kind), text):
        g = m.groups()
        actors = {}
        for tok in g[18].split():
            slot, values = tok.split(":")
            actors[int(slot)] = tuple(int(x) for x in values.split(","))
        out.append({"what": g[0], "frame": int(g[1]), "logic": float(g[2]), "shows": float(g[3]),
                    "phase": int(g[4], 16), "how": int(g[5]), "camera": tuple(int(x) for x in g[6:9]),
                    "player": tuple(int(x) for x in g[12:15]), "rot": tuple(int(x) for x in g[15:18]),
                    "actors": actors, "line": m.group(0)})
    return out


def moves(steps):
    """For each game step's count, how far each thing moved and turned
    from the step before to it, and how much its turn changed from the
    step before's: (place, turn, change) by thing ("camera", "player", an
    actor's slot)."""
    out, turns = {}, {}
    for a, b in zip(steps, steps[1:]):
        if b["frame"] != a["frame"] + 1:
            continue
        pairs = {"camera": (a["camera"], b["camera"], None, None),
                 "player": (a["player"], b["player"], a["rot"], b["rot"])}
        for k, v in b["actors"].items():
            if k in a["actors"]:
                pairs[k] = (a["actors"][k][:3], v[:3], a["actors"][k][3:], v[3:])
        m, now = {}, {}
        for thing, (p, q, r, s) in pairs.items():
            t = tuple(turn(x, y) for x, y in zip(r, s)) if r is not None else (0, 0, 0)
            was = turns.get(thing, t)
            m[thing] = (math.dist(p, q), max(abs(x) for x in t), max(abs(turn(x, y)) for x, y in zip(was, t)))
            now[thing] = t
        turns = now
        out[b["frame"]] = m
    return out


def check(dt, text, base, log_kind="others", say=print, display=False):
    """The checks of a run's output (text) against the baseline's, with
    logic steps of dt: the failures, and what was measured (for
    tools/rates.py). With display, the display's own steps
    (tests/displays.py): each its own length, up to a game step, each
    frame's share its own; dt is then taken as 1."""
    failures = []
    measured = {}
    # the checks of the frames between: with steps shorter than the game's,
    # or the display's, which are each their own length up to a game step
    between = display or dt < 1
    if display:
        dt = Fraction(1)

    run, console = parse(text, log_kind), parse(base, log_kind)
    steps = [e for e in run if e["what"] == "step"]
    base_steps = [e for e in console if e["what"] == "step"]
    frames = [e for e in run if e["what"] == "frame"]
    phases = sorted({e["phase"] for e in steps})

    # The gate.
    if len(base_steps) < 300:
        failures.append(f"{len(base_steps)} game steps logged, too few (--log {log_kind})")
    if [e["line"].split(" logic ")[0] + e["line"].split(" how ")[1] for e in steps] != \
            [e["line"].split(" logic ")[0] + e["line"].split(" how ")[1] for e in base_steps]:
        k = next((i for i, (a, b) in enumerate(zip(steps, base_steps)) if a["line"] != b["line"]),
                 min(len(steps), len(base_steps)))
        failures.append(f"the game steps differ from the console's logic's from step {k} of {len(base_steps)}: "
                        f"{steps[k]['line'][:160] if k < len(steps) else None}")
    if STATE.findall(text) != STATE.findall(base) or not STATE.findall(base):
        failures.append("the game's state differs from the console's logic's (--log state)")
    say(f"others: {len(steps)} game steps the console's logic's, in the phases "
        f"{', '.join(hex(p) for p in phases)}; {len(frames)} frames")

    by_step = {e["frame"]: e for e in steps}
    most = moves(steps)

    def most_around(frame, thing):
        """The most it moved and turned in a game step around the frame's,
        and the most its turn changed from a step to the next."""
        place = angle = change = 0.0
        for f in range(frame - 1, frame + 3):
            p, a, c = most.get(f, {}).get(thing, (0.0, 0, 0))
            place, angle, change = max(place, p), max(angle, a), max(change, c)
        return place, angle, change

    # The picture at the logic's time.
    behind, newest, ahead = [], 0, 0
    if between:
        for e in frames:
            if e["how"] & PAUSED:
                continue
            if not e["how"] & PLACED:
                newest += 1
                continue
            ahead += bool(e["how"] & (RECORDED if log_kind == "replay" else AHEAD))
            if abs(e["shows"] - e["logic"]) > NEAR:
                behind.append(e)
        if behind:
            failures.append(f"{len(behind)} frames show a time other than the logic's, the first "
                            f"{behind[0]['line'][:120]}")
        measured.update(frames=len(frames), ahead=ahead, newest=newest)
        # the views after the flight (the won view, the landing, the crash)
        if ahead < 100 and (log_kind == "replay" or any(p not in (1, 2) for p in phases)):
            failures.append(f"{ahead} frames placed ahead of the last poses, too few to tell")
        if log_kind == "replay":
            say(f"others: every frame placed shows the logic's time ({ahead} toward the recording's next "
                f"frame); {newest} of the newest poses (cuts)")
        else:
            say(f"others: every frame placed shows the logic's time ({ahead} ahead of the last poses, in the "
                f"phases the player does not fly); {newest} of the newest poses (cuts)")

    # Smooth.
    jumps = []
    checked = 0
    worst = {"camera": 0.0, "player": 0.0, "actor": 0.0, "turn": 0.0}
    seen = {}  # thing: its last move (logic time, moved, turned)
    for a, b in zip(frames, frames[1:]):
        h = b["logic"] - a["logic"]
        if not between or h <= 0 or h > float(dt) + NEAR or (a["how"] | b["how"]) & PAUSED:
            seen.clear()
            continue
        if not (a["how"] & PLACED and b["how"] & PLACED) or a["phase"] != b["phase"]:
            seen.clear()
            continue
        frame = int(math.floor(b["logic"] - NEAR))
        things = []
        if a["how"] & CAMERA and b["how"] & CAMERA:
            things.append(("camera", a["camera"], b["camera"], None, None))
        if a["how"] & DRAWN and b["how"] & DRAWN:
            things.append(("player", a["player"], b["player"], a["rot"], b["rot"]))
        for k, v in b["actors"].items():
            if k in a["actors"]:
                things.append((k, a["actors"][k][:3], v[:3], a["actors"][k][3:], v[3:]))
        for thing, p, q, r, s_ in things:
            place, angle, change = most_around(frame, thing)
            if place > CUT:
                seen.pop(thing, None)
                continue  # the game moved it a cut's way in a step
            moved = math.dist(p, q)
            turned = max(abs(turn(x, y)) for x, y in zip(r, s_)) if r is not None else 0
            kind = thing if isinstance(thing, str) else "actor"
            if place > 0:
                worst[kind] = max(worst[kind], moved / (h * place))
            if angle > 0:
                worst["turn"] = max(worst["turn"], turned / (h * angle))
            # no more than its share of the most a game step moved it,
            # and what a catch gives back (at most as much again)
            if moved > SHARE * h * place + SLACK:
                jumps.append((b["logic"], thing, "moved", round(moved), round(h * place)))
            if turned > SHARE * h * angle + change + SLACK_TURN:
                jumps.append((b["logic"], thing, "turned", turned, round(h * angle, 1)))
            # and no frame's move far past the frames' on either side
            last = seen.get(thing)
            # a start from rest or a stop at the whole time is the game's
            # decision there: given back over the game step after it, the
            # move from the frame before or to the frame after changes so
            def stood(f):
                return most.get(f, {}).get(thing, (0,))[0] == 0

            # (the game step this frame is in, or the one before, for the
            # frame before it)
            changed = any(stood(f) != stood(f - 1) for f in (frame, frame - 1))
            # (the moves as speeds, a move for the frame's step: the
            # display's steps are each their own length)
            if last and abs(last[0] - (b["logic"] - h)) < NEAR and not changed:
                lh = last[3]
                if moved > SPIKE * last[1] * h / lh + SLACK and moved > SPIKE * h * place / SHARE + SLACK:
                    jumps.append((b["logic"], thing, "moved past the frame before's", round(moved),
                                  round(last[1])))
                if last[1] > SPIKE * moved * lh / h + SLACK and last[1] > SPIKE * lh * place / SHARE + SLACK:
                    jumps.append((b["logic"], thing, "moved past the frame after's", round(last[1]),
                                  round(moved)))
            seen[thing] = (b["logic"], moved, turned, h)
            checked += 1
    if between:
        if checked < 1000:
            failures.append(f"{checked} moves from a frame to the next checked, too few to tell")
        if jumps:
            failures.append(f"{len(jumps)} things moved further from a frame to the next than the logic step's "
                            f"share of a game step's move, the first {jumps[:3]}")
        say(f"others: {checked} moves from a frame to the next, each within {SHARE} of the logic step's "
            f"share of a game step's (at most, of that share: the camera {worst['camera']:.2f}, the "
            f"player's aircraft {worst['player']:.2f}, an actor {worst['actor']:.2f}, a turn "
            f"{worst['turn']:.2f}) and none past {SPIKE} times the frames' on either side")

    # Bounds at the whole times.
    if between:
        # a whole time: the display's steps come to within a part of
        # 64 x the rate of one (a 9216th at 144 a second), the logic's
        # time printed to 4 places
        whole_near = WHOLE_NEAR if display else NEAR
        place_off = turn_off = 0.0
        whole = places = places_off = places_changed = 0
        given = 0.0
        for e in frames:
            if not e["how"] & PLACED or e["how"] & PAUSED or abs(e["logic"] - round(e["logic"])) > whole_near:
                continue
            rec = by_step.get(int(round(e["logic"])))
            if not rec or rec["phase"] != e["phase"]:
                continue
            whole += 1
            # placed ahead of the last poses, the camera and the player's
            # aircraft are where they were heading, what that is off the
            # game's step given back over the next: by the change of the
            # step's move
            give = {}
            for thing in ("camera", "player"):
                give[thing] = 2.0
                if e["how"] & AHEAD:
                    n = rec["frame"]
                    if n - 1 in by_step and n - 2 in by_step:
                        a, b = by_step[n - 2][thing], by_step[n - 1][thing]
                        heading = [2 * y - x for x, y in zip(a, b)]
                        give[thing] += math.dist(heading, rec[thing])
                    else:
                        give[thing] = math.inf
            if e["how"] & DRAWN and math.dist(e["player"], rec["player"]) > give["player"]:
                failures.append(f"the player's aircraft drawn at the whole time {e['logic']} at {e['player']}, "
                                f"the game's {rec['player']}")
                break
            if e["how"] & CAMERA and math.dist(e["camera"], rec["camera"]) > give["camera"]:
                failures.append(f"the camera drawn at the whole time {e['logic']} at {e['camera']}, the "
                                f"game's {rec['camera']}")
                break
            given = max(given, math.dist(e["camera"], rec["camera"]) if e["how"] & AHEAD else 0)
            n = rec["frame"]
            for k, v in e["actors"].items():
                if k in rec["actors"]:
                    w = rec["actors"][k]
                    # what the step's move changed by from the step before's
                    # (a unit that speeds up, a script's moves): the logic
                    # went on by the step before's, and is off by that
                    change = 0.0
                    if all(k in by_step.get(n - i, {"actors": {}})["actors"] for i in (1, 2)):
                        p1, p2 = by_step[n - 1]["actors"][k], by_step[n - 2]["actors"][k]
                        change = math.dist([x - y for x, y in zip(w[:3], p1[:3])],
                                           [x - y for x, y in zip(p1[:3], p2[:3])])
                    place_off = max(place_off, math.dist(v[:3], w[:3]))
                    places += 1
                    places_changed += ROUND < math.dist(v[:3], w[:3]) <= ROUND + change
                    places_off += math.dist(v[:3], w[:3]) > ROUND + change
                    turn_off = max(turn_off, max(abs(turn(x, y)) for x, y in zip(v[3:], w[3:])))
        if whole < (WHOLE_DISPLAY if display else 40):
            failures.append(f"{whole} frames at a whole time, too few to tell")
        if places_off > ACTORS_OFF * places:
            failures.append(f"{places_off} of {places} actors drawn at a whole time off the game's place, "
                            f"more than {ACTORS_OFF:.0%}")
        if turn_off > ACTOR_TURN:
            failures.append(f"an actor drawn at a whole time {turn_off:.0f} angle units from the game's attitude, "
                            f"more than {ACTOR_TURN}")
        if log_kind == "replay":
            say(f"others: at {whole} whole times the recording's frame drawn as the game's step loaded it: the "
                f"player's aircraft and the camera, the other actors but {places_off} of {places} (within "
                f"{place_off:.0f}), their attitudes within {turn_off:.0f} angle units")
        else:
            say(f"others: at {whole} whole times the player's aircraft and the camera where the game put them "
                f"(ahead of the last poses, within what the change of the step's move gives back: at most "
                f"{given:.0f}), the other actors where the game put them but {places_off} of {places} (within "
                f"{place_off:.0f}; {places_changed} more within the change of their step's move), their "
                f"attitudes within {turn_off:.0f} angle units")

        measured.update(whole=whole, places=places, places_off=places_off, places_changed=places_changed,
                        place_off=place_off,
                        turn_off=turn_off, given=given)
    if between:
        measured.update(checked=checked, jumps=len(jumps), worst=worst)
    measured.update(steps=len(steps), phases=phases)
    return failures, measured


def main():
    dt, work = Fraction(sys.argv[1]), sys.argv[-1]
    log_kind = sys.argv[2] if len(sys.argv) > 3 else "others"
    text = open(os.path.join(work, "output.txt"), errors="replace").read()
    base = open(os.path.join(work, "baseline.txt"), errors="replace").read()
    failures, _ = check(dt, text, base, log_kind)
    for f in failures:
        print("others: " + f)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

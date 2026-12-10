#!/usr/bin/env python3
"""Checks the amounts per step the clock runs (docs/architecture.md,
"Amounts per step"): a flight with logic steps of N/D against the same
flight with the console's logic (the baseline), by the finer state of the
gun's rounds, the missiles, the debris and the sprites at each logic step
(--trace-fine WORK/fine.txt, and WORK/fine-baseline.txt).

- The game is the same: at every game step each thing's record, and the
  amounts of its next step, are those of the console's logic ("seated" and
  "made", the same lines in both runs). With steps shorter than the
  game's the player's aircraft takes the controls in each logic step
  (docs/architecture.md, "The player on the clock"): where a change of
  them fell within a game step (the run says so at its quit) the game
  goes its own way from there, and the lines are the same up to it.
- The things move in the logic itself, by the step's share of their
  amounts: from one logic step to the next a value goes on by the step's
  length times its rate (and half the gravity times the length squared,
  for a piece of debris), up to the whole time and on from the game's
  record past it; a thing is logged at every logic step, so none moves a
  whole game step's amount at once.
- At the whole times they have arrived where the game's step then puts
  them ("arrived" against "seated"), to the thousandth of a unit: the
  rounds, the debris and the sprites always, their amounts being the same
  all through a step; a missile but for those the game's step turned
  otherwise than was worked out ahead (its target shot down in that very
  step), at most MISSILES_OFF of them, and those within MISSILE_FAR of a
  step's flight; the other actors' places but for ACTORS_OFF of them (a
  move of the game's other than by the velocity), and their attitudes,
  turned by the turn of the step before, within ACTOR_TURN of the
  game's (the step's own turn is its decision at the next whole time).

- The frames are drawn from that state (--log placed, when logged): each
  thing with the values its own finer state had at the frame's time. With
  steps shorter than the game's that is the logic's own time while the
  player's aircraft is on the clock (the flight) or a recording is placed
  toward its next frame, read ahead (a replay), and a game step behind it
  otherwise, as the camera is; with the console's logic and
  frames drawn between, the frame's share of the last game step. A thing
  not there yet at that time is drawn where it was made. An actor is
  drawn only at the logic's time (else placed between its poses), and
  with what its values were off the record at the last whole time given
  back over the game step that follows ("arrived" less "seated").

tests/CMakeLists.txt, the fine tests.

    tests/fine.py N/D WORK
"""

import bisect

import math
import os
import re
import sys
from collections import Counter, defaultdict
from fractions import Fraction

LINE = re.compile(r"^(at|arrived|seated|made|drawn|drawn-new) ([\d.]+) (\w+) (\d+):([-\d.e+ ]+) by([-\d.e+ ]+)$", re.M)
OTHER = re.compile(r"left to the game's step \d+; the first of those at step (-?\d+)")
KINDS = ("round", "missile", "debris", "sprite", "actor")
# values kept modulo 4096 by the game (angles)
WRAPS = {"missile": (3, 4, 5), "debris": (3, 4), "actor": (3, 4, 5)}
# an amount the game adds to each step (gravity on a piece's fall)
GAINS = {("debris", 1): 0x744}
# held at 0 once there (a sprite's fade)
LIMITED = {("sprite", 4)}
# at least so many arrivals of each in the run, for the test to tell
WANT = {"round": 300, "missile": 100, "sprite": 300, "actor": 300}
MISSILES_OFF = 0.02  # the share of a missile's steps the game may turn otherwise
MISSILE_FAR = 0.25   # and how far it then is, of the step's flight
# An actor's place arrives where the game's step puts it but for another
# move of the game's (a respawn, a unit put on the ground): at most this
# share of its arrivals. Its attitude turns by the turn of the step before,
# the step's own being its decision at the next whole time: it arrives off
# by the change of a step's turn, at most ACTOR_TURN angle units (an
# aircraft's maneuver moves its rates 2 units a step an axis; some set its
# angles toward a goal by up to 0x21 a step).
ACTORS_OFF = 0.02
ACTOR_TURN = 40
NEAR = 0.002         # in the game's units, 4096 of them a unit of the world


def lines(text):
    out = []
    for m in LINE.finditer(text):
        out.append((m.group(1), float(m.group(2)), m.group(3), int(m.group(4)),
                    tuple(float(x) for x in m.group(5).split()),
                    tuple(float(x) for x in m.group(6).split())))
    return out


def short(kind, k, d):
    """A difference of two values, the short way round for an angle."""
    if k in WRAPS.get(kind, ()):
        d -= 4096 * math.floor(d / 4096 + 0.5)
    return d


def apart(kind, k, a, b):
    return abs(short(kind, k, a - b))


def check(dt, fine, fine_base, output, fewest=WANT, say=print):
    """The checks of a run's finer state (fine, its --trace-fine) against
    the baseline's (fine_base), output being the run's own: the failures,
    and what was measured (for tools/rates.py). fewest: the fewest of each
    kind to tell by (none for a survey of flights where little happens)."""
    run = lines(fine)
    base = lines(fine_base)
    failures = []

    # The game is the same.
    game = [e for e in run if e[0] in ("seated", "made")]
    base_game = [e for e in base if e[0] in ("seated", "made")]
    other = OTHER.search(output)
    follows = dt < 1 and other is not None and int(other.group(1)) >= 0
    if game != base_game and follows:
        k = next((i for i, (a, b) in enumerate(zip(game, base_game)) if a != b),
                 min(len(game), len(base_game)))
        say(f"fine: the controls changed within a game step (first at step {other.group(1)}): the "
            f"records the console's logic's up to line {k} of {len(base_game)}")
        if k < 1000:
            failures.append(f"the things' records differ from the console's logic's from line {k} on, "
                            f"too soon to tell")
    elif game != base_game:
        k = next((i for i, (a, b) in enumerate(zip(game, base_game)) if a != b),
                 min(len(game), len(base_game)))
        failures.append(f"the things' records differ from the console's logic's, from line {k} of "
                        f"{len(base_game)} on: {game[k:k + 1]} against {base_game[k:k + 1]}")

    # The things move by the step's share, and arrive.
    last = {}      # (kind, slot): the last "at" or seat: (time, values, rates, seated)
    arrived = {}   # (kind, slot): the values it came to the whole time with
    landed, off, far = Counter(), Counter(), Counter()
    moved, uneven, longest = Counter(), [], 0.0
    worst = defaultdict(float)
    path = {}      # (kind, slot): the times logged since it was made, and its values at each
    now = 0.0      # the logic's time
    drawn, drawn_new, misdrawn, shares = Counter(), 0, [], set()
    at_logic = 0
    # an actor's: the time of its last seat, and the logic's values less the
    # record's there, which the frames give back over the game step
    catch = {}
    turned_off, turn_most = 0, 0.0
    for what, t, kind, slot, v, r in run:
        key = (kind, slot)
        if what.startswith("drawn"):
            times, values = path.get(key, ((), ()))
            behind = now - t
            shares.add(round(behind * 64))
            # at the logic's time (the player's aircraft on the clock), or
            # a game step behind it
            if dt < 1 and abs(behind) < 1 / 4000:
                at_logic += 1
            elif dt < 1 and abs(behind - 1) > 1 / 4000:
                misdrawn.append((what, t, kind, slot, f"{behind:.4f} of a game step behind the logic"))
            if not times:
                misdrawn.append((what, t, kind, slot, "nothing logged of it"))
            elif what == "drawn-new":
                drawn_new += 1
                if t > times[0] + 1e-6 or max(abs(a - b) for a, b in zip(v, values[0])) > NEAR:
                    misdrawn.append((what, t, kind, slot, "not where it was made"))
            else:
                # its values at the time: those logged at it, or between the two around it
                i = bisect.bisect_right(times, t + 1e-6) - 1
                if i < 0:
                    misdrawn.append((what, t, kind, slot, "drawn from before it was made"))
                    continue
                want = values[i]
                span = 0.0
                if t - times[i] > 1e-6 and i + 1 < len(times):
                    span = times[i + 1] - times[i]
                    share = (t - times[i]) / span
                    want = tuple(a + short(kind, k, b - a) * share
                                 for k, (a, b) in enumerate(zip(values[i], values[i + 1])))
                if key in catch:
                    seat, back = catch[key]
                    rest = min(1.0, max(0.0, 1 - (t - seat)))
                    want = tuple(w + c * rest for w, c in zip(want, back))
                for k in range(len(v)):
                    slack = NEAR + GAINS.get((kind, k), 0) * span * span / 8 + 1e-6
                    if apart(kind, k, v[k], want[k]) > slack:
                        misdrawn.append((what, t, kind, slot, f"value {k} {v[k]}, {want[k]} in the logic"))
                        break
                else:
                    drawn[kind] += 1
            continue
        now = max(now, t)
        if what == "made":
            catch.pop(key, None)
            last[key] = (t, v, None, True)
            arrived.pop(key, None)
            path[key] = ([t], [v])
            continue
        if what != "arrived" and key in path:
            path[key][0].append(t)
            path[key][1].append(v)
        if what == "arrived":
            a = last.get(key)
            if a and a[2] is not None:
                # up to the whole time, by the rates the step began with
                h = t - a[0]
                for k in range(len(v)):
                    slack = NEAR + GAINS.get((kind, k), 0) * h * h / 2 + 1e-6
                    if (kind, k) in LIMITED and v[k] == 0:
                        continue
                    if apart(kind, k, v[k], a[1][k] + h * a[2][k]) > slack:
                        uneven.append((what, t, kind, slot, k, v[k] - a[1][k], h * a[2][k]))
            arrived[key] = v
            continue
        if what == "seated":
            came = arrived.pop(key, None)
            if came is None:
                failures.append(f"{kind} {slot} seated at {t} without having arrived")
                continue
            d = max(apart(kind, k, came[k], v[k]) for k in range(len(v)))
            if kind == "actor":
                # the place apart from the attitude
                turn = max(apart(kind, k, came[k], v[k]) for k in range(3, 6))
                d = max(apart(kind, k, came[k], v[k]) for k in range(3))
                turned_off += turn >= NEAR
                turn_most = max(turn_most, turn)
                catch[key] = (t, tuple(short(kind, k, came[k] - v[k]) for k in range(len(v))))
            if d < NEAR:
                landed[kind] += 1
            else:
                off[kind] += 1
                # of the step's flight (the first three values are the place)
                flight = math.sqrt(sum(x * x for x in r[:3])) or 1.0
                place = math.sqrt(sum((came[k] - v[k]) ** 2 for k in range(3)))
                worst[kind] = max(worst[kind], place / flight)
                if place / flight > MISSILE_FAR:
                    far[kind] += 1
            last[key] = (t, v, None, True)
            continue
        # "at": as the logic step leaves it
        a = last.get(key)
        if a:
            h = t - a[0]
            longest = max(longest, h)
            for k in range(len(v)):
                slack = NEAR + GAINS.get((kind, k), 0) * h * h / 2 + 1e-6
                if (kind, k) in LIMITED and v[k] == 0:
                    continue
                # from a seat, by this line's rates; else by the last line's
                rate = r[k] if a[3] else a[2][k]
                if apart(kind, k, v[k], a[1][k] + h * rate) > slack:
                    uneven.append((what, t, kind, slot, k, v[k] - a[1][k], h * rate))
            if any(r[:3]) and h > 0:
                moved[kind] += 1
        last[key] = (t, v, r, False)

    for kind in KINDS:
        if landed[kind] + off[kind] < fewest.get(kind, 0):
            failures.append(f"{landed[kind] + off[kind]} arrivals of a {kind}, too few to tell (--trace-fine)")
        if kind not in ("missile", "actor") and off[kind]:
            failures.append(f"{off[kind]} of {landed[kind] + off[kind]} arrivals of a {kind} not where the "
                            f"game's step put it")
    if off["missile"] > MISSILES_OFF * (landed["missile"] + off["missile"]):
        failures.append(f"{off['missile']} of {landed['missile'] + off['missile']} arrivals of a missile "
                        f"not where the game's step put it, more than {MISSILES_OFF:.0%}")
    if off["actor"] > ACTORS_OFF * (landed["actor"] + off["actor"]):
        failures.append(f"{off['actor']} of {landed['actor'] + off['actor']} arrivals of an actor's place "
                        f"not where the game's step put it, more than {ACTORS_OFF:.0%}")
    if turn_most > ACTOR_TURN:
        failures.append(f"an actor's attitude arrived {turn_most:.0f} angle units from the game's, more than "
                        f"{ACTOR_TURN}")
    if far["missile"]:
        failures.append(f"{far['missile']} missiles more than {MISSILE_FAR} of a step's flight from where "
                        f"the game's step put them ({worst['missile']:.3f} at most)")
    if uneven:
        failures.append(f"{len(uneven)} values not moved by the step's share of their amount, the first "
                        f"{uneven[0]}")
    if longest > float(dt) + 1e-6 and dt < 1:
        failures.append(f"a thing went {longest:.3f} of a game step between two lines, more than a logic "
                        f"step ({float(dt):.3f})")
    if dt < 1 and min(moved["round"], moved["missile"]) < fewest.get("missile", 0) / float(dt):
        failures.append(f"{dict(moved)} moves within a game step, too few to tell")

    if drawn or drawn_new or misdrawn:
        if misdrawn:
            failures.append(f"{len(misdrawn)} things drawn otherwise than from their finer state, the first "
                            f"{misdrawn[0]}")
        if min(drawn["round"], drawn["missile"], drawn["sprite"]) < fewest.get("missile", 0):
            failures.append(f"{dict(drawn)} things drawn from their finer state, too few to tell (--log placed)")
        if dt == 1 and len(shares) < 3:
            failures.append(f"the frames drew the things at {len(shares)} shares of a game step, not three")
        say(f"fine: {sum(drawn.values())} things drawn from their own state at the frame's time "
            f"({dict(drawn)}), {drawn_new} where they were made; {at_logic} at the logic's time")
    say(f"fine: {len(game)} records at the game's steps as the console's logic's; arrived "
        + ", ".join(f"{kind} {landed[kind]} (off {off[kind]})" for kind in KINDS)
        + f"; a missile off by {worst['missile']:.3f} of a step's flight at most; an actor's attitude "
        f"{turned_off} times off, by {turn_most:.0f} angle units at most; "
        f"{sum(moved.values())} moves by the logic step's share, {float(longest):.3f} of a game step at most")
    measured = dict(records=len(game), landed=dict(landed), off=dict(off), missile_off=worst["missile"],
                    turn_most=turn_most, moved=sum(moved.values()), longest=float(longest),
                    drawn=sum(drawn.values()), at_logic=at_logic)
    return failures, measured


def main():
    dt, work = Fraction(sys.argv[1]), sys.argv[2]

    def read(name):
        return open(os.path.join(work, name), errors="replace").read()

    failures, _ = check(dt, read("fine.txt"), read("fine-baseline.txt"), read("output.txt"))
    for f in failures:
        print("fine: " + f)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

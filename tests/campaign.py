#!/usr/bin/env python3
"""Checks the campaign at a logic rate (docs/testing.md, the campaign
tests): a run of the campaign with framerate=deltatime or a development build's
--logic-dt, against the same campaign with the console's logic (the
baseline), each line of results said as a flight ends and as the next
begins (--log is not needed: src/game/develop.c,
alphaville_develop_results).

- The same missions end, in the same order, the same way (won, lost, a
  landing).
- The results the game keeps of each, as the flight and its debriefing
  left them, are the console's logic's: the stage, the mission's time in
  game steps, the player's hit points at its end, the events, whether it
  went well, the rank, the debriefing's log (the kills, by whom; the
  places of the player's track in it within a cell, TRACK_SLACK: the port
  logs the track in the logic step that holds its time, the console in
  the game's step after, a step's move later), the
  campaign's record (its money, points and play time, kills and times by
  stage) and the shared record (its play time and best times). The
  campaign's flights are won by the development build after 150 game
  steps flown (--finish counts the game's steps), the player at rest; the controls do not change within a game step,
  so the player's step is the game's own and the game is the console's
  at every game step (docs/architecture.md, "The player on the clock"),
  whatever the logic's steps: nothing may differ.
- The steps add up: the logic's clock comes to the game's steps.

tests/CMakeLists.txt, the campaign-logic tests (framerate=deltatime, with steps of
1, a half, 5/24 and a jittered display's).

    tests/campaign.py [BASELINE] WORK

BASELINE: the console's run's output (the campaign test's), else
WORK/baseline.txt.
"""

import os
import re
import sys

ENDS = re.compile(r"develop: [\d.]+ s: (mission \d+(?:'s landing)? ends(?: as \w+)?)")
RESULTS = re.compile(r"develop: [\d.]+ s: results: (?!track)(.*)")
TRACK = re.compile(r"develop: [\d.]+ s: results: track(.*)")
TRACK_SLACK = 1  # cells of the debriefing's map, east and north
CLOCK = re.compile(r"the logic's clock at ([\d.]+) game steps; the display's frames on time (\d+), measured (\d+), "
                   r"waits (\d+), capped at a game step (\d+), the shortest (\d+); calls of the game's frame with no game "
                   r"step (\d+)")
STEPS = re.compile(r"develop: (\d+) logic steps for (\d+) of the flight's")


def main():
    work = sys.argv[-1]
    baseline = sys.argv[1] if len(sys.argv) > 2 else os.path.join(work, "baseline.txt")
    text = open(os.path.join(work, "output.txt"), errors="replace").read()
    base = open(baseline, errors="replace").read()
    failures = []

    ends, base_ends = ENDS.findall(text), ENDS.findall(base)
    if len(base_ends) < 20:
        failures.append(f"{len(base_ends)} missions ended with the console's logic, too few")
    if ends != base_ends:
        k = next((i for i, (a, b) in enumerate(zip(ends, base_ends)) if a != b), min(len(ends), len(base_ends)))
        failures.append(f"the missions' ends differ from the console's logic's from the {k + 1}th: "
                        f"{ends[k:k + 1]} against {base_ends[k:k + 1]}")
    results, base_results = RESULTS.findall(text), RESULTS.findall(base)
    if len(base_results) < 20:
        failures.append(f"{len(base_results)} lines of results with the console's logic, too few")
    differ = [(i, a, b) for i, (a, b) in enumerate(zip(results, base_results)) if a != b]
    if len(results) != len(base_results) or differ:
        first = differ[0] if differ else None
        failures.append(f"the results differ from the console's logic's ({len(results)} lines against "
                        f"{len(base_results)}; {len(differ)} differ, the first {first})")
    tracks, base_tracks = TRACK.findall(text), TRACK.findall(base)
    places = [[tuple(map(int, p.split(","))) for p in t.split()] for t in tracks]
    base_places = [[tuple(map(int, p.split(","))) for p in t.split()] for t in base_tracks]
    off = [(i, a, b) for i, (a, b) in enumerate(zip(places, base_places))
           if len(a) != len(b) or any(abs(p - q) > TRACK_SLACK for pa, pb in zip(a, b) for p, q in zip(pa, pb))]
    moved = sum(pa != pb for a, b in zip(places, base_places) for pa, pb in zip(a, b))
    if len(tracks) != len(base_tracks) or off:
        failures.append(f"the track's places differ from the console's logic's by more than {TRACK_SLACK} cell "
                        f"({len(tracks)} lines against {len(base_tracks)}; the first {off[:1]})")
    clock, steps = CLOCK.search(text), STEPS.search(text)
    if not clock or not steps:
        failures.append("no count of the logic's clock or steps at the quit")
    else:
        time, updates = float(clock.group(1)), int(steps.group(2))
        if not updates <= time < updates + 2:
            failures.append(f"the logic's clock at {time} game steps for {updates} run")
        if int(clock.group(7)):
            failures.append(f"{clock.group(7)} calls of the game's frame ran no game step")
        print(f"campaign: {steps.group(1)} logic steps for {updates} game steps, the clock at {time:.4f}; the "
              f"display's frames on time {clock.group(2)}, measured {clock.group(3)}, waits {clock.group(4)}, "
              f"capped {clock.group(5)}, the shortest {clock.group(6)}; calls with no game step {clock.group(7)}")
    print(f"campaign: {len(ends)} missions ended as with the console's logic's, {len(results)} lines of results "
          f"the same; of the track's places, {moved} a cell off at most")
    for f in failures:
        print("campaign: " + f)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

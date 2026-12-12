#!/usr/bin/env python3
"""Checks the look and the target view (src/game/replace/dat00/fx_spawn.c and
pad_read.c) in a flight flown by tests/scripts/look.txt in the modern preset,
from the camera that --log camera prints; and that the game's state, as
--log state prints it, is the same as in the run of
tests/scripts/look-baseline.txt, which does the same to the game without
the look. tests/CMakeLists.txt, the look test.

    tests/look.py WORK
"""

import math
import os
import re
import sys

CAMERA = re.compile(r"camera: ([\d.]+) s: frame (\d+): mode (\d+) target (-?\d+) "
                    r"forward (-?\d+) (-?\d+) (-?\d+) player (-?\d+) (-?\d+) (-?\d+) "
                    r"place (-?\d+) (-?\d+) (-?\d+) aim (-?\d+) toward (-?\d+) (-?\d+) (-?\d+) "
                    r"up (-?\d+) (-?\d+) (-?\d+) player up (-?\d+) (-?\d+) (-?\d+) whole (\d)")

BOXES = re.compile(r"boxes: frame (\d+): listed (\d+) shown (\d+) added (\d+)")

VIEW = re.compile(r"view: frame (\d+): hud (shown|hidden) (-?\d+) (-?\d+) kept (\d+) gauges (\d+)"
                  r"(?: aircraft drawn (-?\d+) (-?\d+) (-?\d+) at (-?\d+) (-?\d+) (-?\d+)"
                  r" backs (\d+))?")

failures = []


class Frame:
    def __init__(self, m):
        g = m.groups()
        self.t = float(g[0])
        self.number = int(g[1])
        self.mode = int(g[2])
        self.target = int(g[3])  # the camera's actor: 0 the player's
        self.hud = None          # the view's line: shown, dx, dy, kept
        self.gauges = None       # and the speed's and altitude's packets kept
        self.drawn = self.at = self.backs = None
        self.boxes = None        # the target boxes: listed, shown, added
        v = [int(x) for x in g[4:]]
        self.forward, self.player, self.place = v[0:3], v[3:6], v[6:9]
        self.aim, self.toward = v[9], v[10:13]
        self.up, self.player_up = v[13:16], v[16:19]
        self.whole = v[19]       # the aircraft drawn from its whole model


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def unit(a):
    n = math.sqrt(dot(a, a)) or 1
    return [x / n for x in a]


def cos(a, b):
    return dot(unit(a), unit(b))


def angle(a, b):
    return math.degrees(math.acos(max(-1, min(1, cos(a, b)))))


def pans(f, to, what):
    """Over the frames f the view turns to the target (to "toward") or to
    the aircraft's nose ("player") in more than 6 steps, none of them more
    than a quarter of the turn."""
    gone = [angle(x.forward, getattr(x, to)) for x in f]
    steps = [a - b for a, b in zip(gone, gone[1:])]
    turn = gone[0] - gone[-1]
    check(turn > 1 and sum(1 for d in steps if d > 0.02 * turn) > 6 and
          all(d < 0.25 * turn for d in steps), f"{what} ({turn:.1f} degrees, {len(steps)} frames)")


def square_to(a, f):
    """a less its part along f: square to it."""
    u = unit(f)
    d = dot(a, u)
    return [x - d * y for x, y in zip(a, u)]


def roll(x):
    """How far, in degrees, the view's up axis is turned from the level
    view's, looking the same way."""
    return angle(x.up, square_to([0, 1, 0], x.forward))


def right_of(a, b):
    """b is to the right of a, seen from above (y is down)."""
    return a[2] * b[0] - a[0] * b[2] > 0


def between(frames, t0, t1):
    got = [f for f in frames if t0 <= f.t < t1]
    if not got:
        sys.exit(f"look: no frames between {t0} and {t1} s")
    return got


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def main():
    work = sys.argv[1]
    cfg = os.path.join(work, "prefs", "alphaville.cfg")
    replay = os.path.exists(cfg) and "model=replay" in open(cfg).read().split()
    out = open(os.path.join(work, "output.txt")).read()
    frames = [Frame(m) for m in CAMERA.finditer(out)]
    views = {int(m.group(1)): m for m in VIEW.finditer(out)}
    for f in frames:
        m = views.get(f.number)
        if m:
            f.hud = (m.group(2) == "shown", int(m.group(3)), int(m.group(4)), int(m.group(5)))
            f.gauges = int(m.group(6))
            if m.group(7):
                v = [int(x) for x in m.groups()[6:]]
                f.drawn, f.at, f.backs = v[0:3], v[3:6], v[6]
    boxes = {int(m.group(1)): [int(x) for x in m.groups()[1:]] for m in BOXES.finditer(out)}
    for f in frames:
        f.boxes = boxes.get(f.number)

    # The cockpit, the stick a little right and up (4.2 to 4.8 s): the
    # HUD's middle goes with the aircraft's nose, left and down.
    f = between(frames, 4.6, 4.8)
    check(all(x.hud and x.hud[0] and x.hud[1] < -20 and x.hud[2] > 10 for x in f),
          "a little right and up, the HUD's middle moves left and down")
    # The radio's message meanwhile ("Stay with him!", 4.3 to 5.3 s) stays
    # where the game puts it on the screen.
    f = between(frames, 4.3, 5.2)
    check(sum(1 for x in f if x.hud and x.hud[3] > 0) > 20,
          "turned, the radio's message stays on the screen")
    f = between(frames, 5.4, 5.6)
    check(all(x.hud and not x.hud[0] for x in f),
          "looking far to the side, the HUD's middle is not drawn")
    f = between(frames, 6.8, 7.0)
    check(all(x.hud is None or (x.hud[0] and abs(x.hud[1]) <= 2 and abs(x.hud[2]) <= 2)
              for x in f),
          "the HUD's middle back in its place when the view comes back")

    # The cockpit, the stick three quarters right (5 to 5.6 s): the view
    # turned right, past the side (the dead zone taken, 128 degrees of
    # lookside's 180); all the way (5.6 to 6.2 s), behind; and back after.
    f = between(frames, 5.4, 5.6)
    check(all(f.mode == 1 for f in f), "the cockpit's view at the start")
    check(all(110 < angle(x.forward, x.player) < 145 and right_of(x.player, x.forward)
              for x in f),
          "the stick three quarters right turns the view right, 128 degrees")
    f = between(frames, 6.0, 6.2)
    check(all(cos(x.forward, x.player) < -0.999 for x in f),
          "the stick all the way turns the view behind")
    f = between(frames, 6.8, 7.0)
    check(all(cos(x.forward, x.player) > 0.999 for x in f), "the view comes back when let go")

    # R3 (7 to 10 s): behind.
    f = between(frames, 7.1, 10.0)
    check(all(cos(x.forward, x.player) < -0.999 for x in f), "R3 looks back")

    # The stick down (11 to 12 s): straight down (y is down; lookupdown,
    # 90).
    f = between(frames, 11.6, 12.0)
    check(all(x.forward[1] > 4000 for x in f), "the stick down looks straight down")

    # The view turned down and coming back (11 to 12.5 s): a target the
    # game's camera does not show, and the game did not list, boxed where
    # the view shows it.
    f = between(frames, 11.0, 12.5)
    check(any(x.boxes and x.boxes[2] > 0 and x.boxes[1] >= x.boxes[2] for x in f),
          "turned, the view boxes a target the game's camera does not show")

    # Triangle held (13 to 15 s): the view on the target; the target the
    # same after as before. It turns there and back gradually.
    f = between(frames, 13.8, 15.0)
    check(all(x.aim > 0 and cos(x.forward, x.toward) > 0.999 for x in f),
          "triangle held looks at the target")
    pans(between(frames, 13.0, 13.8), "toward", "triangle held turns the view to the target gradually")
    # The aircraft rolled meanwhile, left and then right (13.3 to 14.7 s):
    # the view rolled as it is, not level.
    check(all(cos(x.up, square_to(x.player_up, x.forward)) > 0.995 for x in f),
          "triangle held, the view rolls as the aircraft does")
    check(max(min(roll(x), 180 - roll(x)) for x in f) > 10,
          "the aircraft rolled while triangle is held, the view not level")
    pans(between(frames, 15.0, 15.8), "player", "let go, the view turns back gradually")
    before = between(frames, 12.8, 13.0)[-1].aim
    after = between(frames, 15.6, 15.9)
    check(all(x.aim == before for x in after) and
          all(cos(x.forward, x.player) > 0.999 for x in after),
          "let go, the target is the same and the view the aircraft's")

    # Triangle tapped (16 s): the next target, the view as it was.
    f = between(frames, 16.4, 16.9)
    check(all(x.aim > 0 and x.aim != before for x in f) and
          all(cos(x.forward, x.player) > 0.999 for x in f),
          "triangle tapped picks the next target")

    # L3 (17 s): the view from behind the aircraft (the game's own).
    f = between(frames, 17.4, 18.0)
    check(all(x.mode == 2 and dot(x.place, x.player) < 0 for x in f), "L3 changes the view")

    # From behind, R3 (18 to 21 s): from ahead of the aircraft, looking
    # back at it.
    f = between(frames, 18.1, 21.0)
    check(all(cos(x.forward, x.player) < -0.999 and dot(x.place, x.player) > 0 for x in f),
          "R3 looks back from ahead of the aircraft")

    # Behind the aircraft with the view turned, the aircraft drawn where the
    # world has it in the turned view, not where the game's camera has it.
    f = between(frames, 18.1, 23.0)
    f = [x for x in f if x.drawn]
    check(len(f) > 30 and all(
        math.dist(x.drawn, x.at) < 0.1 * math.sqrt(dot(x.at, x.at)) for x in f),
        f"behind the aircraft, it is drawn where the turned view shows it ({len(f)} frames)")
    # With model=original (the default), the game's model behind the
    # aircraft, and from ahead of it, where the game's camera never is, the
    # backs of the faces that face away drawn too, where that model has
    # gaps. With model=replay, its whole model behind it, turned or not, as
    # the replays draw it, and no backs.
    behind = [x for x in frames if x.mode == 2 and x.target == 0]
    f = between(frames, 18.5, 21.0)
    if replay:
        check(len(behind) > 200 and all(x.whole == 1 for x in behind),
              f"model=replay: behind the aircraft, turned or not, its whole model ({len(behind)} frames)")
        check(f and all(x.backs == 0 for x in f), "model=replay: no faces drawn from the back")
    else:
        check(len(behind) > 200 and not any(x.whole for x in frames),
              f"model=original: behind the aircraft, the game's own model ({len(behind)} frames)")
        check(f and all(x.backs and x.backs > 20 for x in f),
              f"turned, the aircraft's faces drawn from the back too ({f[0].backs if f else 0} faces)")

    # Behind the aircraft, the speed and the altitude at the screen's sides
    # stay there while the view turns; in the cockpit, the tapes go with
    # the nose.
    f = [x for x in between(frames, 18.1, 26.0) if x.gauges is not None]
    check(len(f) > 60 and all(x.gauges > 0 for x in f),
          f"turned behind the aircraft, the speed and the altitude stay ({len(f)} frames)")
    f = [x for x in between(frames, 4.2, 7.0) if x.gauges is not None]
    check(f and all(x.gauges == 0 for x in f),
          "turned in the cockpit, the speed and the altitude tapes go with the nose")

    # From behind, the stick three quarters left (22 to 23 s): the camera
    # goes round to the right of the aircraft, looking left.
    f = between(frames, 22.6, 23.0)
    check(all(not right_of(x.player, x.forward) and 110 < angle(x.forward, x.player) < 145 and
              right_of(x.player, x.place) for x in f),
          "the stick left turns the view left, round the aircraft")

    # From behind, triangle held (24 to 26 s): the view on the target, from
    # behind the aircraft on the line to it.
    f = between(frames, 24.8, 26.0)
    check(all(cos(x.forward, x.toward) > 0.999 and cos(x.place, x.toward) < -0.95 for x in f),
          "triangle held looks at the target from behind the aircraft")

    # The game the same as without the look.
    state = re.findall(r"state: frame \d+: \w+", out)
    base = re.findall(r"state: frame \d+: \w+",
                      open(os.path.join(work, "baseline.txt")).read())
    check(len(state) >= 15 and state == base,
          f"the game's state the same as without the look ({len(state)} digests)")

    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

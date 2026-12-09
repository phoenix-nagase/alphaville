#!/usr/bin/env python3
"""How evenly what the flight draws moves from frame to frame
(docs/refresh-rate.md).

    tools/motion.py TRACE

TRACE is what a development build wrote with --trace-motion PATH[:FROM:COUNT]
(src/game/develop/dat00/disp_slot.c): for each frame drawn, each polygon,
line and sprite of each display slot, with what drew it (the sky, the
ground, the other things, the player's aircraft behind the camera, the HUD,
the text), its texture and its corners on the screen, in the console's
pixels, to the sub-pixel where PsyCross draws them so.

Each polygon is followed to the nearest one of the same kind and texture in
the frames before and after it, and its bend there is how far its corners
are from halfway between theirs: 0 for a polygon moving evenly, half a step
for one that steps on one frame and not the next, the whole jump for one
drawn at another place for a frame. Printed for each kind, at the frames of
the game's updates and at those between them: the polygons followed, and
the median, 90th and 99th percentile of their bends and of their motion
over the two frames.

As a module: bends(path) gives {(kind, at_update): [(bend, motion), ...]}.
"""

import collections
import sys

KINDS = {0: "ground", 1: "objects", 2: "player"}
NEAR = 16.0  # the farthest a polygon is followed to, in the console's pixels


def frames(path):
    """The trace's frames, in order: (between, share, [(kind, key, corners)])."""
    got = collections.OrderedDict()
    packets = None
    with open(path) as f:
        for line in f:
            t = line.split()
            if t[0] == "F":
                frame, between, share, slot = (int(x) for x in t[1:5])
                got.setdefault(frame, (between, share, []))
                packets = got[frame][2]
            else:
                what, entry, slot_kind = int(t[1]), int(t[2]), None
                if slot == 1:
                    slot_kind = "sky"
                elif slot == 2:
                    slot_kind = "text"
                else:
                    slot_kind = KINDS.get(what, "hud" if entry <= 1 else "other")
                corners = [float(x) for x in t[6:]]
                packets.append((slot_kind, (slot, t[4], t[5], len(corners)), corners))
    return list(got.values())


def index(packets):
    """The packets by kind and texture, in buckets of their first corner."""
    found = collections.defaultdict(list)
    for kind, key, corners in packets:
        found[(key, int(corners[0] // NEAR), int(corners[1] // NEAR))].append(corners)
    return found


def nearest(found, key, corners):
    """The corners of the packet of that kind nearest these, or None."""
    best, far = None, NEAR
    bx, by = int(corners[0] // NEAR), int(corners[1] // NEAR)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for other in found.get((key, bx + dx, by + dy), ()):
                d = max(abs(a - b) for a, b in zip(other, corners))
                if d < far:
                    best, far = other, d
    return best


def bends(path):
    """{(kind, at_update): [(bend, motion)]} for the trace at path."""
    got = frames(path)
    indexed = [index(p) for _, _, p in got]
    out = collections.defaultdict(list)
    for i in range(1, len(got) - 1):
        between, share, packets = got[i]
        for kind, key, corners in packets:
            a = nearest(indexed[i - 1], key, corners)
            c = nearest(indexed[i + 1], key, corners)
            if a is None or c is None:
                continue
            bend = max(abs(p - (x + y) / 2) for p, x, y in zip(corners, a, c))
            moved = max(abs(y - x) for x, y in zip(a, c))
            out[(kind, not between)].append((bend, moved))
    return out


def percentile(values, p):
    return values[int(p * (len(values) - 1))] if values else 0.0


def main(argv):
    if len(argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    for (kind, at_update), v in sorted(bends(argv[1]).items()):
        b = sorted(x for x, _ in v)
        m = sorted(y for _, y in v)
        print(f"{kind:8s} {'update' if at_update else 'between':8s} {len(v):7d} followed  "
              f"bend {percentile(b, .5):6.2f} {percentile(b, .9):6.2f} {percentile(b, .99):7.2f}  "
              f"motion {percentile(m, .5):6.2f}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

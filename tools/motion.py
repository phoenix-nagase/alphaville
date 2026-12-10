#!/usr/bin/env python3
"""How evenly what a game draws moves from frame to frame, from PsyCross's
motion trace (PsyX_Trace_* in PsyX_public.h; docs/refresh-rate.md).

    tools/motion.py TRACE [--worst N] [--kind KIND] [--from S] [--to S]

TRACE is the trace's text: Alphaville writes it with --trace-motion in a
development build, and with trace=on and F9 in any (docs/settings.md).
Each scene (a frame drawn) lists its polygons, lines and sprites with their
corners on the screen, to the sub-pixel, and for each corner the projected
vertex it was drawn at: the game's group and object, and the vertex's
number among the object's.

Each polygon is followed to the frames before and after it: to the polygon
of the same display list, code, texture and object with the same vertices
at the same corners (one with none, the nearest), or, for one drawn without
an object (the HUD, the text; a group's things of object -1, its effects),
the nearest of the same kind. A polygon not drawn in the next frame (one
turned away) is not followed. Its kind is the group most of its corners'
vertices belong to (as the trace names them), or "flat LIST" for none.
Printed for
each kind, at the scenes of each sort (their notes without the numbers:
"frame update share" and "frame between share" in Alphaville):

  - bend: how far its corners are from halfway between the frames before
    and after (0 for a polygon moving evenly, half a step for one that
    steps on one frame and not the next, the whole jump for one drawn
    elsewhere for a frame); the median, 90th and 99th percentile, and the
    motion over the two frames;
  - flips: polygons whose texture is in perspective in one of the three
    frames and not in another (its texture jumps);
  - borrowed: corners drawn at a vertex of another group (another thing's
    vertex at the same whole pixel took its place).

--worst N lists the N largest bends, and N flips and borrowed corners,
with the scene, the polygon's kind, object and texture, and its corner's
places in the three frames. --kind keeps one kind; --from and --to the
scenes from S to before S.

As a module: bends(path) gives {(kind, sort): [(bend, motion), ...]}, and
analyse(path) all of it.
"""

import argparse
import collections
import re
import sys

NEAR = 16.0  # the farthest a polygon without vertices is followed, in pixels
NUMBER = re.compile(r"-?\d+")


class Prim:
    __slots__ = ("list", "code", "texture", "persp", "xy", "ids", "kind", "object", "borrowed")


class Scene:
    __slots__ = ("number", "label", "sort", "prims", "by_object", "by_place")


def parse_id(text):
    if text == "-":
        return None
    group, obj, vertex = (int(x, 16) for x in text.split(":"))
    return group, obj, vertex


def read(path, first=None, last=None):
    """The names, and the scenes from first to before last."""
    names, scenes, scene = {}, [], None
    with open(path) as f:
        for line in f:
            t = line.split()
            if not t:
                continue
            if t[0] == "N":
                names[int(t[1])] = " ".join(t[2:])
            elif t[0] == "S":
                number = int(t[1])
                scene = None
                if (first is not None and number < first) or (last is not None and number >= last):
                    continue
                scene = Scene()
                scene.number = number
                scene.label = " ".join(t[2:])
                scene.sort = " ".join(w for w in t[2:] if not NUMBER.fullmatch(w)) or "-"
                scene.prims = []
                scenes.append(scene)
            elif t[0] == "P" and scene is not None:
                scene.prims.append(prim(t, names))
    for s in scenes:
        s.by_object = collections.defaultdict(list)
        s.by_place = collections.defaultdict(list)
        for k, p in enumerate(s.prims):
            if p.object is not None:
                s.by_object[key_of(p)].append(p)
            else:
                x, y = p.xy[0]
                s.by_place[(p.list, p.code, p.texture, len(p.xy), int(x // NEAR), int(y // NEAR))].append(k)
    return names, scenes


NO_OBJECT = 0xFFFFFFFF


def prim(t, names):
    p = Prim()
    p.list, p.code, p.texture, p.persp = int(t[1]), t[2], t[3], t[4] == "1"
    p.xy, p.ids = [], []
    for i in range(int(t[5])):
        x, y, ident = t[6 + i * 3: 9 + i * 3]
        p.xy.append((float(x), float(y)))
        p.ids.append(parse_id(ident))
    groups = collections.Counter(i[0] for i in p.ids if i)
    if groups:
        group = groups.most_common(1)[0][0]
        p.kind = names.get(group, str(group))
        objs = collections.Counter(i[1] for i in p.ids if i and i[0] == group)
        p.object = objs.most_common(1)[0][0]
        # the group's things with no object of their own (-1): numbered as
        # they are drawn, so followed as the HUD's are
        if p.object == NO_OBJECT:
            p.object = None
        p.borrowed = [k for k, i in enumerate(p.ids) if i and i[0] != group]
    else:
        p.kind = "flat " + names.get(p.list, str(p.list))
        p.object = None
        p.borrowed = []
    return p


def distance(p, q):
    return max(max(abs(a[0] - b[0]), abs(a[1] - b[1])) for a, b in zip(p.xy, q.xy))


def follow(scene, p):
    """The polygon of scene that p is, or None: of the same list, code,
    texture and object, the one with the same vertices at the same corners;
    without an object, the nearest of the same kind."""
    if p.object is not None:
        # the same vertices at the same corners; one with them all at whole
        # pixels, the nearest. Two faces side by side share vertices, and a
        # face that is not drawn in the next frame (turned away) is not the
        # other one moved
        known = any(p.ids)
        best, far = None, None
        for q in scene.by_object.get(key_of(p), ()):
            if known and q.ids != p.ids:
                continue
            d = distance(p, q)
            if far is None or d < far:
                best, far = q, d
        return best
    x, y = p.xy[0]
    best, far = None, NEAR
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            key = (p.list, p.code, p.texture, len(p.xy), int(x // NEAR) + dx, int(y // NEAR) + dy)
            for k in scene.by_place.get(key, ()):
                q = scene.prims[k]
                d = distance(p, q)
                if d < far:
                    best, far = q, d
    return best


def key_of(p):
    return (p.list, p.code, p.texture, len(p.xy), p.kind, p.object)


def fmt(xy):
    return f"({xy[0]:.2f}, {xy[1]:.2f})"


def fmt_id(ident, names):
    return f"{names.get(ident[0], ident[0])} {ident[1]:x}" if ident else "no"


def analyse(path, first=None, last=None, kind=None):
    """{(kind, sort): {"bends": [(bend, motion)], "flips": n, "followed": n,
    "borrowed": n, "corners": n}}, and the cases: [(size, what, text)]."""
    names, scenes = read(path, first, last)
    out = collections.defaultdict(lambda: {"bends": [], "flips": 0, "followed": 0, "borrowed": 0, "corners": 0})
    cases = []
    for n in range(1, len(scenes) - 1):
        before, scene, after = scenes[n - 1], scenes[n], scenes[n + 1]
        for p in scene.prims:
            if kind and p.kind != kind:
                continue
            r = out[(p.kind, scene.sort)]
            r["corners"] += len(p.xy)
            what = "" if p.object is None else f" object {p.object:x}"
            where = f"scene {scene.number} ({scene.label}): {p.kind}{what} texture {p.texture}"
            for c in p.borrowed:
                r["borrowed"] += 1
                cases.append((0.0, "borrowed", f"{where} corner {c} at {fmt(p.xy[c])} drawn at "
                              f"{fmt_id(p.ids[c], names)}'s vertex"))
            a, c = follow(before, p), follow(after, p)
            if a is None or c is None:
                continue
            r["followed"] += 1
            bend, corner = 0.0, 0
            for k, (here, x, y) in enumerate(zip(p.xy, a.xy, c.xy)):
                b = max(abs(here[0] - (x[0] + y[0]) / 2), abs(here[1] - (x[1] + y[1]) / 2))
                if b > bend:
                    bend, corner = b, k
            moved = max(max(abs(x[0] - y[0]), abs(x[1] - y[1])) for x, y in zip(a.xy, c.xy))
            r["bends"].append((bend, moved))
            cases.append((bend, "bend", f"{where} corner {corner} bends {bend:.2f}: {fmt(a.xy[corner])} -> "
                          f"{fmt(p.xy[corner])} -> {fmt(c.xy[corner])}"))
            if not (p.persp == a.persp == c.persp):
                r["flips"] += 1
                cases.append((bend, "flip", f"{where} in perspective {int(a.persp)} {int(p.persp)} "
                              f"{int(c.persp)}, corners {' '.join(fmt(xy) for xy in p.xy)}"))
    return out, cases


def bends(path):
    """{(kind, sort): [(bend, motion), ...]} for the trace at path."""
    out, _ = analyse(path)
    return {k: v["bends"] for k, v in out.items()}


def percentile(values, p):
    return values[int(p * (len(values) - 1))] if values else 0.0


def main(argv):
    parser = argparse.ArgumentParser(description="How evenly what a game draws moves (see the source).")
    parser.add_argument("trace")
    parser.add_argument("--worst", type=int, default=0, metavar="N")
    parser.add_argument("--kind")
    parser.add_argument("--from", dest="first", type=int, metavar="S")
    parser.add_argument("--to", dest="last", type=int, metavar="S")
    args = parser.parse_args(argv[1:])
    out, cases = analyse(args.trace, args.first, args.last, args.kind)
    for (kind, sort), r in sorted(out.items()):
        b = sorted(x for x, _ in r["bends"])
        m = sorted(y for _, y in r["bends"])
        print(f"{kind:12s} {sort:20s} {r['followed']:7d} followed  bend {percentile(b, .5):5.2f} "
              f"{percentile(b, .9):5.2f} {percentile(b, .99):6.2f}  motion {percentile(m, .5):5.2f}  "
              f"flips {r['flips']}  borrowed {r['borrowed']} of {r['corners']}")
    if args.worst:
        for what, title in (("bend", "bends"), ("flip", "flips"), ("borrowed", "borrowed corners")):
            worst = sorted((c for c in cases if c[1] == what), key=lambda c: -c[0])[:args.worst]
            if worst:
                print(f"\nworst {title}:")
                for _, _, text in worst:
                    print("  " + text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

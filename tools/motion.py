#!/usr/bin/env python3
"""How evenly what a game draws moves from frame to frame, from PsyCross's
motion trace (PsyX_Trace_* in PsyX_public.h; docs/refresh-rate.md).

    tools/motion.py TRACE [--worst N] [--kind KIND] [--from S] [--to S]
                          [--texels [STEP]]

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
"frame update share" and "frame between share" in Alphaville, "menu ..." in
its menus):

  - bend: how far its corners are from halfway between the frames before
    and after (0 for a polygon moving evenly, half a step for one that
    steps on one frame and not the next, the whole jump for one drawn
    elsewhere for a frame); the median, 90th and 99th percentile, and the
    motion over the two frames. A corner of a mesh's polygon that is
    behind the camera or nearer than its near plane (by its depth in the
    trace) is not drawn, the polygon being cut there, and is left out; so
    is one more than 4096 pixels from the screen, where a polygon passing
    beside the camera has a corner, moving by screens a frame;
  - flips: polygons whose texture is in perspective in one of the three
    frames and not in another (its texture jumps);
  - borrowed: corners drawn at a vertex of another group (another thing's
    vertex at the same whole pixel took its place);
  - whole: corners drawn at no vertex, at the whole pixel the game gave,
    in a polygon whose other corners have theirs (none in a mesh).

--worst N lists the N largest bends, and N flips and borrowed corners,
with the scene, the polygon's kind, object and texture, and its corner's
places in the three frames. --kind keeps one kind; --from and --to the
scenes from S to before S.

--texels follows the textures rather than the polygons, from the places
in the texture (u, v) and depths the trace gives a textured polygon's
corners (traces without them have none to follow). A place in a texture,
the middle of a texel every STEP (16) each way, is drawn where the polygon
whose texture holds it puts it: by the triangles the GPU draws, its corners
weighed in perspective by their depths when it has them. It is known by
its kind, object, texture page, palette and place in the texture, and
followed to the nearest such place in the frames before and after (within
64 pixels, and only where it is the nearest to that one too: two polygons
with the same texture are not taken for one moved; and to the place a
polygon with the same places in the texture draws, when there is one: a
building's sides have the same texture, each its own polygon), whatever
polygons draw it, so it moves evenly however the polygons are cut. On a mesh's polygon
that reaches behind the camera, the places before its near plane (depth 1)
are followed. Printed for each kind and sort of scene:

  - bend: as above, for the places drawn by the same polygon (by its
    places in the texture) in the three frames;
  - jumps: the places whose polygon is not the same in the three frames
    (a game cutting a polygon finer as it comes closer, or a level of
    detail changing), their bends, and the largest; 0 where the texture
    stays put on the surface as the polygons change.

--worst N then lists the N largest jumps and bends, with the scene, the
kind, object, texture, the place in it and its depth, its places in the
three frames, and for a jump the polygons that drew it (their places in
the texture).

As a module: bends(path) gives {(kind, sort): [(bend, motion), ...]},
analyse(path) all of it, and analyse_texels(path) the same for the
textures: {(kind, sort): {"bends": [(bend, motion)], "jumps": [...]}}.
"""

import argparse
import collections
import re
import sys

NEAR = 16.0  # the farthest a polygon without vertices is followed, in pixels
NUMBER = re.compile(r"-?\d+")


class Prim:
    __slots__ = ("list", "code", "texture", "persp", "xy", "ids", "kind", "object", "borrowed",
                 "page", "clut", "uv", "depth")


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
    corners = int(t[5])
    for i in range(corners):
        x, y, ident = t[6 + i * 3: 9 + i * 3]
        p.xy.append((float(x), float(y)))
        p.ids.append(parse_id(ident))
    # a textured one's page, palette, and each corner's place in the texture
    # and depth (none in a trace written before they were added)
    rest = t[6 + corners * 3:]
    if len(rest) == 2 + corners * 3:
        p.page, p.clut = int(rest[0], 16), int(rest[1], 16)
        p.uv = [(int(rest[2 + i * 3]), int(rest[3 + i * 3])) for i in range(corners)]
        p.depth = [float(rest[4 + i * 3]) for i in range(corners)]
    else:
        p.page = p.clut = p.uv = p.depth = None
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


def behind(p, k):
    """Whether a polygon's corner k is behind the camera or nearer than the
    near plane (a mesh's, by its depth): it is not drawn there, the polygon
    being cut at the plane, and its place is not followed. Nor is one far
    off the screen (a mesh's polygon passing beside the camera: the GPU
    cuts it at the screen's edge)."""
    if abs(p.xy[k][0]) > FAR_OFF or abs(p.xy[k][1]) > FAR_OFF:
        return True
    return p.depth is not None and p.depth[k] != 0.0 and p.depth[k] < NEAR_DEPTH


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
    "borrowed": n, "whole": n, "corners": n}}, and the cases: [(size, what,
    text)]."""
    names, scenes = read(path, first, last)
    out = collections.defaultdict(lambda: {"bends": [], "flips": 0, "followed": 0, "borrowed": 0, "whole": 0,
                                           "corners": 0})
    cases = []
    for n in range(1, len(scenes) - 1):
        before, scene, after = scenes[n - 1], scenes[n], scenes[n + 1]
        for p in scene.prims:
            if kind and p.kind != kind:
                continue
            r = out[(p.kind, scene.sort)]
            r["corners"] += len(p.xy)
            if any(p.ids):
                r["whole"] += sum(1 for i in p.ids if not i)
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
                if behind(p, k) or behind(a, k) or behind(c, k):
                    continue
                b = max(abs(here[0] - (x[0] + y[0]) / 2), abs(here[1] - (x[1] + y[1]) / 2))
                if b > bend:
                    bend, corner = b, k
            moved = max((max(abs(x[0] - y[0]), abs(x[1] - y[1]))
                         for k, (x, y) in enumerate(zip(a.xy, c.xy)) if not (behind(a, k) or behind(c, k))),
                        default=0.0)
            r["bends"].append((bend, moved))
            cases.append((bend, "bend", f"{where} corner {corner} bends {bend:.2f}: {fmt(a.xy[corner])} -> "
                          f"{fmt(p.xy[corner])} -> {fmt(c.xy[corner])}"))
            if not (p.persp == a.persp == c.persp):
                r["flips"] += 1
                cases.append((bend, "flip", f"{where} in perspective {int(a.persp)} {int(p.persp)} "
                              f"{int(c.persp)}, corners {' '.join(fmt(xy) for xy in p.xy)}"))
    return out, cases


NEAR_DEPTH = 1.0  # a place nearer than this is not drawn: PsyCross's near plane for meshes
FAR_OFF = 4096.0  # a corner farther than this from the screen's origin is not followed, in pixels
STEP = 16  # the places in a texture followed: every STEP texels each way, at their middles
NEAR_TEXEL = 64.0  # the farthest a place in a texture is followed from one frame to the next, in pixels


def triangles(p):
    """The triangles a polygon is drawn as, by its corners: a quad cut on its
    second and fourth corners' diagonal (PsyCross's TriangulateQuad)."""
    return ((0, 1, 2),) if len(p.xy) == 3 else ((0, 1, 3), (1, 3, 2))


def texels_of(scene, step, kind=None):
    """{(kind, object, page, palette, u, v): [(x, y, depth, cover), ...]}:
    where the scene's textured polygons drew each place in their textures
    every step texels (the middles of texels u, v with u and v multiples of
    step), found in the polygon whose texture holds it and placed as the
    GPU interpolates (in perspective by its corners' depths, when it has
    them), with its depth there (0 for none) and the polygon's places in the
    texture (its cover, which tells the polygons drawing the same texture
    apart)."""
    out = collections.defaultdict(list)
    for p in scene.prims:
        if p.uv is None or len(p.xy) < 3 or (kind and p.kind != kind):
            continue
        # in perspective with every corner's depth; a mesh's corner behind
        # the camera has a negative one (PsyCross writes it where its line
        # through the camera meets the screen's plane), and the place is
        # still the corners' weighed by their depths, where its own is
        # before the camera
        persp = p.persp and all(d != 0.0 for d in p.depth)
        cover = tuple(p.uv)
        seen = set()
        for tri in triangles(p):
            (u0, v0), (u1, v1), (u2, v2) = (p.uv[i] for i in tri)
            det = (u1 - u0) * (v2 - v0) - (u2 - u0) * (v1 - v0)
            if det == 0:
                continue
            # texel k * step's middle lies between u0 and u1 for k from
            # ceil((u0 - 0.5) / step), that is -(-u0 // step), to (u1 - 1) // step
            us = [k * step + 0.5 for k in range(-(-min(u0, u1, u2) // step), (max(u0, u1, u2) - 1) // step + 1)]
            vs = [k * step + 0.5 for k in range(-(-min(v0, v1, v2) // step), (max(v0, v1, v2) - 1) // step + 1)]
            for u in us:
                for v in vs:
                    if (u, v) in seen:
                        continue
                    m1 = ((u - u0) * (v2 - v0) - (u2 - u0) * (v - v0)) / det
                    m2 = ((u1 - u0) * (v - v0) - (u - u0) * (v1 - v0)) / det
                    m0 = 1.0 - m1 - m2
                    if m0 < 0.0 or m1 < 0.0 or m2 < 0.0:
                        continue
                    seen.add((u, v))
                    m = (m0, m1, m2)
                    if persp:
                        depth = sum(m[j] * p.depth[i] for j, i in enumerate(tri))
                        if depth < NEAR_DEPTH:
                            continue
                        weight = [m[j] * p.depth[i] / depth for j, i in enumerate(tri)]
                    else:
                        depth, weight = 0.0, m
                    x = sum(weight[j] * p.xy[i][0] for j, i in enumerate(tri))
                    y = sum(weight[j] * p.xy[i][1] for j, i in enumerate(tri))
                    out[(p.kind, p.object, p.page, p.clut, u, v)].append((x, y, depth, cover))
    return out


def nearest(places, x, y, cover=None):
    """The nearest of places to (x, y), within NEAR_TEXEL; with cover, the
    nearest drawn by a polygon of that cover, if any is."""
    best, far = None, NEAR_TEXEL
    same, same_far = None, NEAR_TEXEL
    for q in places:
        d = max(abs(q[0] - x), abs(q[1] - y))
        if d < far:
            best, far = q, d
        if q[3] == cover and d < same_far:
            same, same_far = q, d
    return same or best


def fmt_cover(cover):
    return "[" + " ".join(f"{u},{v}" for u, v in cover) + "]"


def texture_changes(scenes, kind=None):
    """The polygons whose places in the texture are not what they were in
    the scene before: [text], and how many were found in both scenes. A
    polygon is known by its kind, object, texture page and its corners'
    vertices (a mesh's face, or a polygon of the game's with all its
    corners found): a face a game draws with another part of its texture
    far than near (a smaller copy of the picture) changes where it comes
    closer."""
    changed, followed = [], 0
    before = {}
    for s in scenes:
        here = {}
        for p in s.prims:
            if p.uv is None or p.object is None or not all(p.ids) or (kind and p.kind != kind):
                continue
            here[(p.kind, p.object, p.page, tuple(i[2] for i in p.ids))] = p.uv
        for key, uv in here.items():
            was = before.get(key)
            if was is None:
                continue
            followed += 1
            if was != uv:
                changed.append(f"scene {s.number} ({s.label}): {key[0]} object {key[1]:x} page {key[2]:04x} "
                               f"vertices {' '.join(str(n) for n in key[3])}: texture "
                               f"{' '.join(f'{u},{v}' for u, v in was)} -> {' '.join(f'{u},{v}' for u, v in uv)}")
        before = here
    return changed, followed


def analyse_texels(path, first=None, last=None, kind=None, step=STEP, changes=None):
    """{(kind, sort): {"bends": [(bend, motion)], "jumps": [(bend,
    motion)]}}, and the cases: [(size, what, text)]. changes, a list, is
    given texture_changes' two results for the same scenes. Each place in a
    texture (texels_of) is followed to the frames before and after, to the
    nearest place of the same texture, place in it and object; its bend is
    how far it is from halfway between them. A jump is one whose polygon
    (its cover) is not the same in the three frames: the polygons drawing it
    changed, as when a game cuts a polygon finer as it comes closer."""
    names, scenes = read(path, first, last)
    out = collections.defaultdict(lambda: {"bends": [], "jumps": []})
    cases = []
    if changes is not None:
        changes.extend(texture_changes(scenes, kind))
    maps = [texels_of(s, step, kind) for s in scenes[:2]]
    for n in range(1, len(scenes) - 1):
        maps.append(texels_of(scenes[n + 1], step, kind))
        before, here, after = maps[-3:]
        scene = scenes[n]
        for key, places in here.items():
            a_all, c_all = before.get(key), after.get(key)
            if not a_all or not c_all:
                continue
            r = out[(key[0], scene.sort)]
            for place in places:
                x, y, depth, cover = place
                # the nearest each way, and only if this is the nearest to it
                # there: of two polygons with the same texture, one not drawn
                # in the frame before or after is not the other one moved
                # (a face of several with the same texture, as a building's
                # sides have, is followed while it is drawn: to the place
                # its own polygon draws, when one with its cover does)
                a, c = nearest(a_all, x, y, cover), nearest(c_all, x, y, cover)
                if a is None or c is None or nearest(places, a[0], a[1], a[3]) is not place \
                        or nearest(places, c[0], c[1], c[3]) is not place:
                    continue
                bend = max(abs(x - (a[0] + c[0]) / 2), abs(y - (a[1] + c[1]) / 2))
                moved = max(abs(a[0] - c[0]), abs(a[1] - c[1]))
                jump = not (a[3] == cover == c[3])
                r["jumps" if jump else "bends"].append((bend, moved))
                what = "" if key[1] is None else f" object {key[1]:x}"
                text = (f"scene {scene.number} ({scene.label}): {key[0]}{what} page {key[2]:04x} "
                        f"palette {key[3]:04x} texel {int(key[4])},{int(key[5])} depth {depth:.0f} "
                        f"bends {bend:.2f}: {fmt((a[0], a[1]))} -> {fmt((x, y))} -> {fmt((c[0], c[1]))}")
                if jump:
                    text += f", drawn by {fmt_cover(a[3])} {fmt_cover(cover)} {fmt_cover(c[3])}"
                cases.append((bend, "texel jump" if jump else "texel bend", text))
        maps.pop(0)
        # only the worst are listed
        if len(cases) > 20000:
            cases = sorted(cases, key=lambda c: -c[0])[:10000]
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
    parser.add_argument("--texels", type=int, nargs="?", const=STEP, metavar="STEP")
    args = parser.parse_args(argv[1:])
    if args.texels:
        return main_texels(args)
    out, cases = analyse(args.trace, args.first, args.last, args.kind)
    for (kind, sort), r in sorted(out.items()):
        b = sorted(x for x, _ in r["bends"])
        m = sorted(y for _, y in r["bends"])
        print(f"{kind:12s} {sort:20s} {r['followed']:7d} followed  bend {percentile(b, .5):5.2f} "
              f"{percentile(b, .9):5.2f} {percentile(b, .99):6.2f}  motion {percentile(m, .5):5.2f}  "
              f"flips {r['flips']}  borrowed {r['borrowed']}  whole {r['whole']} of {r['corners']}")
    if args.worst:
        for what, title in (("bend", "bends"), ("flip", "flips"), ("borrowed", "borrowed corners")):
            worst = sorted((c for c in cases if c[1] == what), key=lambda c: -c[0])[:args.worst]
            if worst:
                print(f"\nworst {title}:")
                for _, _, text in worst:
                    print("  " + text)
    return 0


def main_texels(args):
    out, cases = analyse_texels(args.trace, args.first, args.last, args.kind, args.texels)
    for (kind, sort), r in sorted(out.items()):
        b = sorted(x for x, _ in r["bends"])
        j = sorted(x for x, _ in r["jumps"])
        m = sorted(y for _, y in r["bends"] + r["jumps"])
        print(f"{kind:12s} {sort:20s} {len(b) + len(j):7d} texels  bend {percentile(b, .5):5.2f} "
              f"{percentile(b, .9):5.2f} {percentile(b, .99):6.2f}  motion {percentile(m, .5):5.2f}  "
              f"jumps {len(j)}: {percentile(j, .5):5.2f} {percentile(j, .9):5.2f} {percentile(j, .99):6.2f} "
              f"max {j[-1] if j else 0.0:.2f}")
    if args.worst:
        for what, title in (("texel jump", "texel jumps"), ("texel bend", "texel bends")):
            worst = sorted((c for c in cases if c[1] == what), key=lambda c: -c[0])[:args.worst]
            if worst:
                print(f"\nworst {title}:")
                for _, _, text in worst:
                    print("  " + text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

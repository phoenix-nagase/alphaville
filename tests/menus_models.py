#!/usr/bin/env python3
"""Checks the menus' models at the display's rate drawn by their depths
(depthbuffer=on, docs/refresh-rate.md): the hangar's aircraft
(tests/scripts/menus-hangar.txt) or KEY CONFIG's controller
(tests/scripts/menus-keycfg.txt) at 240 frames a second, once with
depthbuffer=on (WORK's motion.txt) and once with depthbuffer=off (baseline-motion.txt),
the game's order. tests/CMakeLists.txt, the menus-models tests.

The game sorts a model's faces far to near by their middles' depths; two
faces that overlap, nearly as far, change places in its table from one
update to the next as the model turns, and the farther is drawn over the
nearer, then under it again: the model flickers through itself.

Each frame's 3D polygons (those in perspective) are drawn again here, on
a grid of points STEP of the console's pixels apart over the model, in
their order, those drawn by their depths (5th field 2) tested by the
depth their corners were projected at; at each point the face on top is
known by its texture (its page, palette and places in the texture). A
fight is a point whose face on top in one update differs from the update
before's and the one after's, which agree, while those three updates
cover it with both faces: the two faces changed places there, and back.

- depthbuffer=on: every polygon on the models' texture pages
  drawn by their depths (the room and its props, on another, keep the
  game's order); with depthbuffer=off none;
- depthbuffer=off: at least MIN_FIGHTS fights (the measure sees the flicker);
- depthbuffer=on: at most a tenth of depthbuffer=off's.

    tests/menus_models.py hangar|keycfg WORK
"""

import collections
import math
import os
import sys

# the grid: the model's part of the screen in the console's pixels (the
# menus' traces' 480 lines), and the points' spacing
BOXES = {"hangar": (-54, 120, 374, 440), "keycfg": (70, 200, 250, 450)}
# the models' texture pages: the aircraft's two, the controller's
PAGES = {"hangar": ("000c", "000d"), "keycfg": ("000b",)}
STEP = 2.0
MIN_FIGHTS = 20


def scenes(path):
    """Each update's scene (not the frames between): its 3D polygons, in
    their order, as (corners, face, depths or None)."""
    cur = None
    for line in open(path):
        t = line.split()
        if not t:
            continue
        if t[0] == "S":
            if cur is not None:
                yield cur
            cur = [] if "update" in t else None
        elif t[0] == "P" and cur is not None and t[4] != "0":
            n = int(t[5])
            rest = t[6 + 3 * n:]
            if len(rest) < 2 + 3 * n:
                continue
            xy = [(float(t[6 + 3 * i]), float(t[7 + 3 * i])) for i in range(n)]
            face = (t[2], rest[0], rest[1], tuple(sorted((rest[2 + 3 * i], rest[3 + 3 * i]) for i in range(n))))
            depths = [float(rest[4 + 3 * i]) for i in range(n)] if t[4] == "2" else None
            cur.append((xy, face, depths))
    if cur is not None:
        yield cur


def cover(box, grid, zbuf, a, b, c, face, depths):
    """The points of triangle abc: face on top of what was there, or, drawn
    by its depths, where nothing nearer of its kind is."""
    x0, x1 = max(box[0], min(a[0], b[0], c[0])), min(box[2], max(a[0], b[0], c[0]))
    y0, y1 = max(box[1], min(a[1], b[1], c[1])), min(box[3], max(a[1], b[1], c[1]))
    if x0 > x1 or y0 > y1:
        return
    d = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    if d == 0:
        return
    for j in range(math.ceil((y0 - box[1]) / STEP - 0.5), math.floor((y1 - box[1]) / STEP - 0.5) + 1):
        py = box[1] + (j + 0.5) * STEP
        for i in range(math.ceil((x0 - box[0]) / STEP - 0.5), math.floor((x1 - box[0]) / STEP - 0.5) + 1):
            px = box[0] + (i + 0.5) * STEP
            w0 = (b[0] - px) * (c[1] - py) - (b[1] - py) * (c[0] - px)
            w1 = (c[0] - px) * (a[1] - py) - (c[1] - py) * (a[0] - px)
            w2 = (a[0] - px) * (b[1] - py) - (a[1] - py) * (b[0] - px)
            if not ((w0 >= 0 and w1 >= 0 and w2 >= 0) or (w0 <= 0 and w1 <= 0 and w2 <= 0)):
                continue
            if depths:
                inv = (w0 / depths[0] + w1 / depths[1] + w2 / depths[2]) / d
                z = 1.0 / inv if inv > 0 else math.inf
                if z > zbuf.get((i, j), math.inf):
                    continue
                zbuf[(i, j)] = z
            grid.setdefault((i, j), []).append(face)


def draw(box, polygons):
    grid, zbuf = {}, {}
    for xy, face, depths in polygons:
        tri = [(0, 1, 2)] if len(xy) == 3 else [(0, 1, 2), (0, 2, 3)]
        for k in tri:
            cover(box, grid, zbuf, *(xy[i] for i in k), face, depths and [depths[i] for i in k])
    return grid


def measure(path, box, pages):
    """(fights, updates, polygons on the models' pages, of them by their depths)"""
    last = collections.deque(maxlen=3)
    fights = updates = polygons = deep = 0
    for polygons_now in scenes(path):
        models = [p for p in polygons_now if p[1][1] in pages]
        polygons += len(models)
        deep += sum(1 for p in models if p[2])
        last.append(draw(box, polygons_now))
        updates += 1
        if len(last) < 3:
            continue
        a, b, c = last
        for k, vs in b.items():
            us, ws = a.get(k), c.get(k)
            if not us or not ws:
                continue
            u, v, w = us[-1], vs[-1], ws[-1]
            if u == w and v != u and v in us and u in vs and v in ws:
                fights += 1
    return fights, updates, polygons, deep


def check(ok, text):
    print(("ok: " if ok else "FAILED: ") + text)
    return ok


def main():
    kind, work = sys.argv[1], sys.argv[2]
    box = BOXES[kind]
    on = measure(os.path.join(work, "motion.txt"), box, PAGES[kind])
    off = measure(os.path.join(work, "baseline-motion.txt"), box, PAGES[kind])
    print(f"depthbuffer=on: {on[0]} fights in {on[1]} updates, {on[3]} of {on[2]} of the models' polygons by their depths")
    print(f"depthbuffer=off: {off[0]} fights in {off[1]} updates, {off[3]} of {off[2]} by their depths")
    good = check(on[1] >= 50 and off[1] >= 50, f"the {kind}'s updates traced both ways ({on[1]}, {off[1]})")
    good &= check(on[2] > 0 and on[3] == on[2], "depthbuffer=on: every one of the models' polygons by their depths")
    good &= check(off[2] > 0 and off[3] == 0, "depthbuffer=off: none by their depths")
    good &= check(off[0] >= MIN_FIGHTS, f"depthbuffer=off: the faces fight, {off[0]} times (at least {MIN_FIGHTS})")
    good &= check(on[0] * 10 <= off[0], f"depthbuffer=on: {on[0]} fights, a tenth of depthbuffer=off's or fewer")
    if not good:
        print("menus_models: failed")
        sys.exit(1)


main()

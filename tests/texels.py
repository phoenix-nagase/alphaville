#!/usr/bin/env python3
"""Checks how evenly the ground's textures move on the screen as the
aircraft comes down toward the ground and flies low over it, in a flight
flown by tests/scripts/low.txt with --draws 4 and --trace-motion
WORK/motion.txt (the texels test). tools/motion.py --texels follows places
in the ground's textures, every 16 texels, from frame to frame, where the
GPU draws them, whatever polygon draws them:

  - nearly all of them (99 in 100) bend from the line through the frames
    before and after by at most BEND_LIMIT, at the updates' frames and at
    those between;
  - the jumps: a place whose polygons change from one frame to the next
    bends by at most the mode's JUMP_LIMIT. Ace Combat 2 cuts a ground
    cell's polygons in four, again and again, as it comes closer
    (map_subdiv_quad, map_subdiv_tri), each cut's places in the texture
    halved and rounded down, so at each cut the texture moves by up to a
    texel; and a quad that is not a parallelogram, or not flat, changes its
    shape and its texture's lie where the cuts begin (the cuts' middle is
    on the other diagonal than the GPU's).

The modes, by the vertices setting the run had (docs/settings.md):

  native (the default): the ground as meshes, uncut (docs/native-3d.md).
    No place jumps: 0 of a million in the test's flight, where the game's
    polygons jumped by up to 2.36 pixels. The limit is a little above 0,
    for a place on the edge two polygons share, which either may be found
    to draw, bending as any place does.
  precise: the game's polygons, cut, where the GTE projected them (0.4's):
    up to 2.4 pixels (a step of 4.7), at the cuts nearest the camera.
  high: native, in the flight of tests/scripts/high.txt (the texels-high
    test), up through 15000 units, where the game draws the high ground's
    pattern (map_draw_rows_high), and over, the nose coming down fast: the
    same limit for the jumps, and no limit for the bends, which the turn
    makes (the high ground's quads in the fog are fanned in four, each
    piece with the fog of its own depth, and drawn whole nearer: their
    textures must not move where that changes).
  far: native, in mission 2's mountains flown the same way (the
    texels-far and texels-far-off tests). The game's far faces there have a half-size copy of
    their texture (bit 30 of a face's flags, Bellissima's map_draw_tris):
    two cells from the camera the ground changed from the copy to the
    whole picture. With mipmapping=on, the default (or off), a face has the whole
    picture at every distance: no face's places in its texture change
    from one frame to the next (tools/motion.py's texture_changes), far
    faces were drawn with the whole picture, and no place jumps.
  far-console: the same with mipmapping=console, the far faces with the copy as
    the game's (the texels-far-console test): faces do change, which is
    what the check above would see.
  buildings: native, the buildings' textures (the map's objects, drawn
    as meshes with the ground) in the title's demo, where the recording
    flies low through a city, the frames between two of its camera's cuts
    traced (the texels-buildings test): no place jumps, of 40 thousand.
    No limit for the bends: the recording's camera does not move evenly.
  buildings-precise: the same with vertices=precise, the game's polygons:
    a building's faces are cut as the ground's are, and jump by up to 30
    pixels, 700 of 35 thousand places.

    tests/texels.py [native|precise|far|far-console|high|buildings|buildings-precise] WORK
"""

import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import motion  # noqa: E402

BEND_LIMIT = 0.15  # in the console's pixels; 0.07 to 0.12, native and precise
# 0.00, 2.36 and 0.11; the buildings' 0.00 and 30.12
JUMP_LIMIT = {"native": 0.05, "precise": 2.5, "far": 0.05, "far-console": 0.05, "high": 0.15, "buildings": 0.05,
              "buildings-precise": 35.0}
# at least so many followed
PLACES = {"native": 50000, "precise": 50000, "far": 50000, "far-console": 50000, "high": 5000, "buildings": 5000,
          "buildings-precise": 5000}
NO_BEND_LIMIT = ("high", "buildings", "buildings-precise")
SORTS = ("frame between share", "frame update share")


def main(argv):
    mode = argv[1] if len(argv) > 2 else "native"
    KIND = "buildings" if mode.startswith("buildings") else "ground"
    changes = []
    out, _ = motion.analyse_texels(os.path.join(argv[-1], "motion.txt"), kind=KIND, changes=changes)
    failures = []
    changed, followed = changes
    if not mode.endswith("precise"):
        # a mesh's face keeps its part of the texture; with mipmapping=off the
        # game's far faces have their half-size copies
        print(f"texels: {mode}: {followed} faces followed from frame to frame, {len(changed)} with other places "
              f"in their texture than the frame before")
        if mode == "far-console":
            if not changed:
                failures.append("no face changed its texture: the far faces have no half-size copies here")
        elif changed:
            failures.append(f"{len(changed)} faces changed their places in the texture: {changed[0]}")
    for sort in SORTS:
        r = out.get((KIND, sort))
        where = f"{KIND} at the {sort.split()[1]} frames"
        bends = sorted(b for b, _ in r["bends"]) if r else []
        jumps = sorted(b for b, _ in r["jumps"]) if r else []
        if len(bends) < PLACES[mode]:
            failures.append(f"{where}: {len(bends)} places in the textures followed, too few")
            continue
        p99 = motion.percentile(bends, 0.99)
        worst = jumps[-1] if jumps else 0.0
        print(f"texels: {mode}: {where}: {len(bends) + len(jumps)} places followed, 99 in 100 bend {p99:.2f} "
              f"or less; {len(jumps)} jump as their polygons change, nine in ten by "
              f"{motion.percentile(jumps, 0.9):.2f} or less, the most {worst:.2f}")
        if mode not in NO_BEND_LIMIT and p99 > BEND_LIMIT:
            failures.append(f"{where}: 99 in 100 bend up to {p99:.2f}, more than {BEND_LIMIT}")
        if worst > JUMP_LIMIT[mode]:
            failures.append(f"{where}: a jump of {worst:.2f}, more than {JUMP_LIMIT[mode]}")
    if not mode.endswith("precise"):
        # the ground was given as meshes, every face
        with open(os.path.join(argv[-1], "output.txt"), errors="replace") as f:
            text = f.read()
        import re
        m = re.search(r"(\d+) faces of the ground given as meshes, (\d+) without a packet", text)
        d = re.search(r"(\d+) meshes drawn, (\d+) polygons, (\d+) left out", text)
        if not m or not d:
            failures.append("the run does not count the ground's meshes")
        elif int(m.group(1)) < 10000 or int(m.group(2)) or int(d.group(3)):
            failures.append(f"{m.group(1)} faces of the ground as meshes, {m.group(2)} without a packet, "
                            f"{d.group(3)} not drawn")
        else:
            print(f"texels: {mode}: {m.group(1)} faces of the ground given as meshes, none left out")
        w = re.search(r"(\d+) far faces of the ground with the whole picture", text)
        if mode == "far" and (not w or int(w.group(1)) < 1000):
            failures.append("no far faces were drawn with the whole picture in place of the game's half-size copy")
        elif mode == "far-console" and (not w or int(w.group(1))):
            failures.append("far faces were drawn with the whole picture with mipmapping=console")
    for f in failures:
        print("texels: " + f, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

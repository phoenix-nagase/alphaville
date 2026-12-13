#!/usr/bin/env python3
"""The player's own model for an aircraft (docs/models.md): a file
models/N.obj in the player's folder, drawn for the game's model.

    tests/model_file.py write PREFS      before the run: writes PREFS/models/0.obj
    tests/model_file.py look|replay WORK after it: checks the run

The file is made here, not taken from anything: a dart of TRIANGLES
triangles, a square pyramid 1 long whose base, SPAN wide and HEIGHT high,
is its tail and whose apex its nose, coloured by the vertex, without
normals (the port works them out).

One flight flown twice, with the file (WORK/output.txt) and without it
(the baseline), both with --log state,settings: "look", the look test's
flight with the default model=original, the model seen from behind;
"replay", a mission won and its replay with model=remastered, the whole
models.

  - the file is read and said: aircraft 0, its vertices and triangles;
  - the game's state is the baseline's;
  - where the baseline draws the player's aircraft (look: the frames with
    the model from behind, by its lit corners; replay: the frames with
    its whole model lit), the file's model is drawn, once a frame, and
    nowhere else; of its TRIANGLES triangles, those that face the camera,
    1 to TRIANGLES - 1;
  - it takes the game's model's place: those frames have fewer meshes
    than the baseline's (the game's model is a mesh a face, the file's
    one mesh), and none of the game's faces of it is lit (look: no lit
    corners; replay: no face lit by the sun);
  - it is where the game's model is, and as large: the middle of its box,
    placed in the camera's space as its vertices are, is within APART of
    the game model's box's diagonal of that box's middle, placed as the
    game's vertices are; and its box's diagonal is within SIZE of the
    game's;
  - without the file, nothing is replaced.
"""

import os
import re
import sys

SPAN, HEIGHT = 0.65, 0.3   # of its length: about an aircraft's
TRIANGLES = 6
APART = 0.02               # the two boxes' middles are fitted together
SIZE = (0.8, 1.25)         # the dart's box against an aircraft's, fitted by length
FRAME = re.compile(r"settings: frame (\d+) at [\d.]+ s: .*?; meshes (\d+) .*? aircraft whole (\d) .*?"
                   r"; sunlit (\d+) lit corners (\d+); replaced (\d+) triangles (\d+)")

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def write(prefs):
    os.makedirs(os.path.join(prefs, "models"), exist_ok=True)
    w, h = SPAN / 2, HEIGHT / 2
    with open(os.path.join(prefs, "models", "0.obj"), "w") as f:
        f.write("# a test's dart: x to the right, y up, z to the tail\n")
        f.write("v 0 0 0 0.9 0.2 0.2\n")           # the nose
        for x, y in ((-w, -h), (w, -h), (w, h), (-w, h)):
            f.write(f"v {x} {y} 1 0.6 0.6 0.7\n")  # the tail's corners
        # the sides, anti-clockwise from outside, and the tail as a quad
        f.write("f 1 3 2\nf 1 4 3\nf 1 5 4\nf 1 2 5\nf 2 3 4 5\n")


def read(path):
    text = open(path).read()
    return {
        "text": text,
        "frames": [tuple(int(x) for x in m.groups()) for m in FRAME.finditer(text)],
        "states": re.findall(r"state: frame \d+: \w+", text),
        "said": re.search(r"models: models/0.obj: aircraft 0 from the player's file, (\d+) vertices, (\d+) triangles",
                          text),
        "summary": re.search(r"the player's own model drawn (\d+) times for the game's, (\d+) triangles; in the "
                             r"camera's space its box's middle ([\d.]+) of the game model's box at most from that "
                             r"one's, its size ([\d.]+) to ([\d.]+) of it", text),
    }


def main():
    if sys.argv[1] == "write":
        write(sys.argv[2])
        return
    which, work = sys.argv[1], sys.argv[2]
    own = read(os.path.join(work, "output.txt"))
    base = read(os.path.join(work, "baseline.txt"))

    check(own["said"] is not None and int(own["said"].group(2)) == TRIANGLES and base["said"] is None,
          f"the file read: {own['said'].group(1) if own['said'] else '?'} vertices, "
          f"{own['said'].group(2) if own['said'] else '?'} triangles; none without it")
    check(len(own["states"]) >= 8 and own["states"] == base["states"],
          f"the game's state the same as without the file ({len(own['states'])} digests)")
    check(len(own["frames"]) > 300 and len(own["frames"]) == len(base["frames"]),
          f"the frames logged ({len(own['frames'])}, {len(base['frames'])} without the file)")
    if failures or own["summary"] is None or base["summary"] is None:
        check(own["summary"] is not None and base["summary"] is not None, "the runs' counts said")
        sys.exit(1)

    # the baseline's frames with the player's aircraft: lit corners (look,
    # the model from behind) or faces lit by the sun (replay, model=remastered)
    drawn = [b[4] > 0 if which == "look" else b[3] > 0 for b in base["frames"]]
    pairs = list(zip(own["frames"], base["frames"], drawn))
    there = [(o, b) for o, b, d in pairs if d]
    check(len(there) > 100 and all(o[5] == 1 for o, b in there),
          f"the file's model drawn once in each frame the game's is ({len(there)})")
    check(all(o[5] == 0 for o, b, d in pairs if not d), "and in no other frame")
    faces = [o[6] for o, b in there]
    check(all(1 <= n < TRIANGLES for n in faces),
          f"its triangles that face the camera: {min(faces)} to {max(faces)} of {TRIANGLES}")
    # (the meshes are counted as they are drawn, a frame after they are
    # given: the first frame of a view counts the frame before it)
    fewer = sum(o[1] < b[1] for o, b in there)
    check(fewer >= len(there) - 2 and all(o[1] == b[1] for o, b, d in pairs if not d),
          f"fewer meshes in those frames than with the game's model, one mesh for a mesh a face ({fewer} of "
          f"{len(there)}), the same in the others")
    check(all(o[3] == 0 and o[4] == 0 for o in own["frames"]), "none of the game's faces of it lit")
    s = own["summary"]
    check(int(s.group(1)) >= len(there), f"over the run drawn {s.group(1)} times, {s.group(2)} triangles")
    check(float(s.group(3)) <= APART,
          f"its box's middle within {APART} of the game model's box of that one's ({s.group(3)})")
    check(SIZE[0] <= float(s.group(4)) and float(s.group(5)) <= SIZE[1],
          f"its box {s.group(4)} to {s.group(5)} of the game model's (within {SIZE[0]} to {SIZE[1]})")
    check(base["summary"].group(1) == "0" and all(b[5] == 0 for b in base["frames"]),
          "without the file, nothing replaced")

    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

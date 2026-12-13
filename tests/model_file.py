#!/usr/bin/env python3
"""The player's own model for an aircraft (docs/models.md): a file
models/N.obj, N.gltf or N.glb in the player's folder, drawn for the game's
model.

    tests/model_file.py write [KIND] PREFS      before the run: writes PREFS/models/0.KIND
    tests/model_file.py look|replay [KIND] WORK after it: checks the run

KIND is obj (the default), gltf (with its data in a .bin beside it), glb,
or textured: a .glb whose dart has no colours but a texture, a picture of
PICTURE pixels a side made here, each triangle with it.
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

import json
import os
import re
import struct
import sys
import zlib

SPAN, HEIGHT = 0.65, 0.3   # of its length: about an aircraft's
TRIANGLES = 6
PICTURE = 8
APART = 0.02               # the two boxes' middles are fitted together
SIZE = (0.8, 1.25)         # the dart's box against an aircraft's, fitted by length
FRAME = re.compile(r"settings: frame (\d+) at [\d.]+ s: .*?; meshes (\d+) .*? aircraft whole (\d) .*?"
                   r"; sunlit (\d+) lit corners (\d+); replaced (\d+) triangles (\d+) textured (\d+) pixel (\d+)")

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def dart():
    """The dart in an OBJ's axes (x right, y up, z to the tail): its five
    vertices (the nose first) with their colours, and its faces, their
    corners anti-clockwise seen from outside."""
    w, h = SPAN / 2, HEIGHT / 2
    vertices = [((0, 0, 0), (0.9, 0.2, 0.2))]
    for x, y in ((-w, -h), (w, -h), (w, h), (-w, h)):
        vertices.append(((x, y, 1), (0.6, 0.6, 0.7)))
    faces = [(0, 2, 1), (0, 3, 2), (0, 4, 3), (0, 1, 4), (1, 2, 3, 4)]
    return vertices, faces


def write_obj(path):
    vertices, faces = dart()
    with open(path, "w") as f:
        f.write("# a test's dart: x to the right, y up, z to the tail\n")
        for (x, y, z), (r, g, b) in vertices:
            f.write(f"v {x} {y} {z} {r} {g} {b}\n")
        for face in faces:
            f.write("f " + " ".join(str(i + 1) for i in face) + "\n")


def picture():
    """A PNG of PICTURE by PICTURE pixels, RGB, a pattern of four colours."""
    rows = b"".join(b"\0" + b"".join(bytes(((x * 32) & 255, (y * 32) & 255, 255 if (x ^ y) & 4 else 64))
                                      for x in range(PICTURE)) for y in range(PICTURE))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", PICTURE, PICTURE, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def write_gltf(path, kind):
    """The same dart as glTF 2.0: in the format's axes (x to the left, y up,
    z forward), its colours linear, the tail's quad as two triangles; or
    textured, without colours, each vertex a place in the picture."""
    vertices, faces = dart()

    def linear(c):
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4

    data = b"".join(struct.pack("<3f", -x, y, -z) for (x, y, z), _ in vertices)
    if kind == "textured":
        # the nose at the picture's top, the tail's corners about its foot
        data += b"".join(struct.pack("<2f", u, v) for u, v in ((0.5, 0), (0, 1), (1, 1), (1, 0.6), (0, 0.6)))
        data += b"\0" * 20
    else:
        data += b"".join(struct.pack("<3f", *(linear(c) for c in rgb)) for _, rgb in vertices)
    triangles = [t for face in faces for t in ([face] if len(face) == 3 else [face[:3], (face[0],) + face[2:]])]
    data += b"".join(struct.pack("<3H", *t) for t in triangles)
    data += b"\0" * (-len(data) % 4)
    image = len(data)
    if kind == "textured":
        data += picture()
        data += b"\0" * (-len(data) % 4)
    xs = [-p[0] for p, _ in vertices]
    ys = [p[1] for p, _ in vertices]
    zs = [-p[2] for p, _ in vertices]
    doc = {
        "asset": {"version": "2.0", "generator": "tests/model_file.py"},
        "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": "dart"}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "COLOR_0": 1}, "indices": 2}]}],
        "buffers": [{"byteLength": len(data)}],
        "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": 60},
                        {"buffer": 0, "byteOffset": 60, "byteLength": 60},
                        {"buffer": 0, "byteOffset": 120, "byteLength": 6 * len(triangles)}],
        "accessors": [{"bufferView": 0, "componentType": 5126, "count": 5, "type": "VEC3",
                       "min": [min(xs), min(ys), min(zs)], "max": [max(xs), max(ys), max(zs)]},
                      {"bufferView": 1, "componentType": 5126, "count": 5, "type": "VEC3"},
                      {"bufferView": 2, "componentType": 5123, "count": 3 * len(triangles), "type": "SCALAR"}],
    }
    if kind == "textured":
        primitive = doc["meshes"][0]["primitives"][0]
        primitive["attributes"] = {"POSITION": 0, "TEXCOORD_0": 1}
        primitive["material"] = 0
        doc["accessors"][1]["type"] = "VEC2"
        doc["bufferViews"].append({"buffer": 0, "byteOffset": image, "byteLength": len(picture())})
        doc["materials"] = [{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}]
        doc["textures"] = [{"source": 0}]
        doc["images"] = [{"bufferView": 3, "mimeType": "image/png"}]
    if kind == "gltf":
        doc["buffers"][0]["uri"] = "0.bin"
        with open(os.path.join(os.path.dirname(path), "0.bin"), "wb") as f:
            f.write(data)
        with open(path, "w") as f:
            json.dump(doc, f)
        return
    text = json.dumps(doc).encode()
    text += b" " * (-len(text) % 4)
    with open(path, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(text) + 8 + len(data)))
        f.write(struct.pack("<I4s", len(text), b"JSON") + text)
        f.write(struct.pack("<I4s", len(data), b"BIN\0") + data)


def extension(kind):
    return "glb" if kind == "textured" else kind


def write(prefs, kind):
    os.makedirs(os.path.join(prefs, "models"), exist_ok=True)
    path = os.path.join(prefs, "models", "0." + extension(kind))
    if kind == "obj":
        write_obj(path)
    else:
        write_gltf(path, kind)


def read(path, kind):
    text = open(path).read()
    return {
        "text": text,
        "frames": [tuple(int(x) for x in m.groups()) for m in FRAME.finditer(text)],
        "states": re.findall(r"state: frame \d+: \w+", text),
        "said": re.search(r"models: models/0\." + extension(kind) + r": aircraft 0 from the player's file, "
                          r"(\d+) vertices, (\d+) triangles(?:, (\d+) of them textured by a picture of (\d+)x(\d+))?",
                          text),
        "summary": re.search(r"the player's own model drawn (\d+) times for the game's, (\d+) triangles; in the "
                             r"camera's space its box's middle ([\d.]+) of the game model's box at most from that "
                             r"one's, its size ([\d.]+) to ([\d.]+) of it", text),
    }


def main():
    kind = sys.argv[2] if len(sys.argv) > 3 else "obj"
    if sys.argv[1] == "write":
        write(sys.argv[-1], kind)
        return
    which, work = sys.argv[1], sys.argv[-1]
    own = read(os.path.join(work, "output.txt"), kind)
    base = read(os.path.join(work, "baseline.txt"), kind)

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

    # the texture: every triangle drawn with it, and lit per pixel (where
    # the game lights the model, shading=pixel); none without one
    if kind == "textured":
        said = own["said"]
        check(said.group(3) == str(TRIANGLES) and said.group(4) == said.group(5) == str(PICTURE),
              f"its texture read: {said.group(3)} triangles with a picture of {said.group(4)}x{said.group(5)}")
        check(all(o[7] == o[6] for o, b in there) and all(o[7] == 0 for o, b, d in pairs if not d),
              f"each of its triangles drawn with it ({sum(o[7] for o, b in there)} over the frames)")
        check(all(o[8] == o[7] for o, b in there), f"and lit per pixel ({sum(o[8] for o, b in there)})")
    else:
        check(all(o[7] == 0 and o[8] == 0 for o in own["frames"]), "no texture, none lit per pixel")

    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

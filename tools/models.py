#!/usr/bin/env python3
"""Counts what the game's aircraft models hold, from your disc image
(docs/models.md): for each of the 24 aircraft the player flies, the model
seen from behind it (its body and its moving parts, lit by the sun) and
the three whole models the replays and the other views draw, near, middle
and far.

    tools/models.py "Ace Combat 2 (USA).cue" [--csv]

For each model: its faces (triangles and quads) and vertices; the edges
only one face has (open: a model with gaps has them where faces are left
out); and for the whole near model, which model=remastered lights on
normals worked out from its faces, how many of its faces' corners take
the smooth normal of the faces about them and how many keep their face's
own (an edge sharper than 60 degrees), worked out as the port does
(src/game/replace/dat00/flt_main_models.inc). The last column is how many
of the body's vertices lie at a place of the near model's: the two are
separate models, not one with faces left out.

It reads the disc image and prints numbers; nothing of the game's data is
written anywhere. The image is a .cue with its .bin beside it, a .bin, or
an .iso (2352-byte or 2048-byte sectors); the USA release's layout
(the archive's entries 30 to 53, one an aircraft).
"""

import math
import os
import struct
import sys

NAMES = ["A-4", "F-4", "KF-C7", "A-6", "F-16", "X-29", "A-10", "MiG-29", "F-14", "F-117A", "R-M01", "EF-2000",
         "F/A-18E", "Su-35", "YF-23A", "F-22", "MiG-21", "SF-35", "Su-25", "TND-F3", "MiG-31", "SF-39", "F-15S",
         "XFA-27"]
FIRST = 30   # the archive's entry of aircraft 0
CREASE = 0.5  # the cosine of 60 degrees


class Disc:
    def __init__(self, path):
        if path.lower().endswith(".cue"):
            for line in open(path, errors="replace"):
                if line.strip().upper().startswith("FILE"):
                    path = os.path.join(os.path.dirname(path), line.split('"')[1])
                    break
        self.f = open(path, "rb")
        head = self.f.read(16)
        self.raw = head[:12] == b"\x00" + b"\xff" * 10 + b"\x00"
        self.size, self.skip = (2352, 16 if head[15] == 1 else 24) if self.raw else (2048, 0)

    def read(self, sector, count):
        out = bytearray()
        for i in range(count):
            self.f.seek((sector + i) * self.size + self.skip)
            out += self.f.read(2048)
        return bytes(out)

    def file(self, name):
        """(first sector, bytes) of a file of the root directory."""
        root = self.read(16, 1)[156:190]
        sector, size = struct.unpack_from("<I4xI", root, 2)
        entries = self.read(sector, (size + 2047) // 2048)
        at = 0
        while at < len(entries):
            n = entries[at]
            if n == 0:
                at = (at // 2048 + 1) * 2048
                continue
            found = entries[at + 33:at + 33 + entries[at + 32]].decode("ascii", "replace").split(";")[0]
            if found == name:
                return struct.unpack_from("<I4xI", entries, at + 2)
            at += n
        sys.exit(f"{name} is not on the disc")


def model(data, at):
    """A model at an offset of an aircraft's file: its vertices and its
    faces, each a tuple of vertex numbers in the game's order."""
    ntri, nquad, tag, nvert = struct.unpack_from("<BBHB", data, at)
    if tag == 0x5940:
        faces = struct.unpack_from("<H", data, at + 10)[0]
        first, colours = at + 12, lambda corners: 1
    else:
        faces = struct.unpack_from("<H", data, at + 6)[0]
        first, colours = at + 8, (lambda corners: corners) if tag == 0x5930 else (lambda corners: 1)
    vertices = [struct.unpack_from("<3h", data, first + 8 * i) for i in range(nvert)]
    out, rec = [], at + faces
    for f in range(ntri + nquad):
        corners = 3 if f < ntri else 4
        idx = data[rec:rec + 4]
        out.append(tuple(idx[:corners]))
        rec += 4 * (1 + colours(corners) + corners)
    return vertices, out


def open_edges(vertices, faces):
    places = {}
    ids = [places.setdefault(v, len(places)) for v in vertices]
    edges = {}
    for f in faces:
        if any(i >= len(ids) for i in f):
            continue
        ring = f if len(f) == 3 else (f[0], f[1], f[3], f[2])
        for i in range(len(ring)):
            a, b = ids[ring[i]], ids[ring[(i + 1) % len(ring)]]
            edges[(min(a, b), max(a, b))] = edges.get((min(a, b), max(a, b)), 0) + 1
    return sum(1 for n in edges.values() if n == 1)


def cross(a, b, c, sign):
    u = [b[i] - a[i] for i in range(3)]
    v = [c[i] - a[i] for i in range(3)]
    return [sign * (u[1] * v[2] - u[2] * v[1]), sign * (u[2] * v[0] - u[0] * v[2]), sign * (u[0] * v[1] - u[1] * v[0])]


def normals(vertices, faces):
    """(corners with the smooth normal, corners with their face's own), as
    the port works them out."""
    places = {}
    ids = [places.setdefault(v, len(places)) for v in vertices]
    total = [[0.0, 0.0, 0.0] for _ in places]
    own = []
    for f in faces:
        if any(i >= len(ids) for i in f):
            own.append(None)
            continue
        n = cross(vertices[f[0]], vertices[f[1]], vertices[f[2]], -1.0)
        if len(f) == 4:
            m = cross(vertices[f[1]], vertices[f[2]], vertices[f[3]], 1.0)
            n = [n[i] + m[i] for i in range(3)]
        own.append(n)
        for i in f:
            for k in range(3):
                total[ids[i]][k] += n[k]
    smooth = sharp = 0
    for f, n in zip(faces, own):
        if n is None:
            continue
        length = math.sqrt(sum(x * x for x in n))
        for i in f:
            t = total[ids[i]]
            tl = math.sqrt(sum(x * x for x in t))
            if length > 0 and (tl == 0 or sum(t[k] * n[k] for k in range(3)) < CREASE * tl * length):
                sharp += 1
            else:
                smooth += 1
    return smooth, sharp


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) != 1:
        sys.exit(__doc__)
    csv = "--csv" in sys.argv
    disc = Disc(args[0])
    archive, _ = disc.file("ACE2.DAT")
    table = disc.read(archive, 1)
    version, count = struct.unpack_from("<II", table, 0)
    if version != 1 or count < FIRST + len(NAMES):
        sys.exit("not the archive this tool knows")
    table = disc.read(archive, (8 + count * 8 + 2047) // 2048)
    head = ("aircraft", "body faces", "vertices", "open", "moving parts", "their faces", "near faces", "vertices",
            "open", "middle faces", "far faces", "smooth corners", "sharp corners", "body vertices at near's places")
    rows = []
    for n, name in enumerate(NAMES):
        size, offset = struct.unpack_from("<II", table, 8 + 8 * (FIRST + n))
        data = disc.read(archive + offset, ((size & 0xFFFFFFF) * 4 + 2047) // 2048)
        parts = struct.unpack_from("<12H", data, 42)
        far, middle, near = struct.unpack_from("<3H", data, 156)
        body = model(data, parts[0])
        moving = [model(data, p) for p in parts[1:] if p]
        whole = [model(data, at) for at in (near, middle, far)]
        smooth, sharp = normals(*whole[0])
        shared = len(set(body[0]) & set(whole[0][0]))
        rows.append((f"{n} {name}", len(body[1]), len(body[0]), open_edges(*body), len(moving),
                     sum(len(m[1]) for m in moving), len(whole[0][1]), len(whole[0][0]), open_edges(*whole[0]),
                     len(whole[1][1]), len(whole[2][1]), smooth, sharp, shared))
    if csv:
        print(",".join(head))
        for r in rows:
            print(",".join(str(x) for x in r))
        return
    print("| " + " | ".join(head) + " |")
    print("|" + "---|" * len(head))
    for r in rows:
        print("| " + " | ".join(str(x) for x in r) + " |")
    numbers = list(zip(*[r[1:] for r in rows]))
    print("| all | " + " | ".join(str(sum(c)) for c in numbers) + " |")


if __name__ == "__main__":
    main()

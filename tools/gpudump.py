#!/usr/bin/env python3
"""Read GPU dumps (https://github.com/ps1dev/standards, GPUDUMP.md): what a
game sent the PlayStation's GPU, as Alphaville writes it (--gpudump in a
development build) and as emulators such as PCSX-Redux record it.

    tools/gpudump.py list DUMP [--vblank N]   the commands, one a line
    tools/gpudump.py diff A B [--vblank N] [--vblank-b M]
                                              the commands that differ

Each command is decoded (a primitive's kind, colours, vertices, texture
coordinates, texture page and palette; a drawing or display setting; an
image's rectangle), so that two dumps of the same moment, one of the
console's game and one of the port, can be compared line by line. A
command's line starts with the vblank it was sent in, counted from the
dump's start: --vblank keeps that one only (the dump's state, before the
trace begins, is -1).
"""

import argparse
import difflib
import struct
import sys

GP0, GP1, VSYNC, DISCARD, READBACK, TRACE_BEGIN = 0, 1, 2, 3, 4, 5


def packets(path):
    """(type, words) for each packet of the dump at path."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:10] != b"PSXGPUDUMP":
        sys.exit(f"{path}: not a GPU dump")
    pos = 16
    while pos + 4 <= len(data):
        (header,) = struct.unpack_from("<I", data, pos)
        n, kind = header & 0xFFFFFF, header >> 24
        pos += 4
        words = struct.unpack_from(f"<{n}I", data, pos)
        pos += 4 * n
        yield kind, words


def gp0_length(words, i):
    """The number of words of the GP0 command at words[i], or None when they
    are not all there (a polyline's, up to its end mark)."""
    c = words[i] >> 24
    if c in (0x02,):
        return 3
    if 0x20 <= c <= 0x3F:
        n = 4 if c & 0x08 else 3
        per = 1 + (1 if c & 0x04 else 0)
        extra = (n - 1) if c & 0x10 else 0
        return 1 + n * per + extra
    if 0x40 <= c <= 0x5F:
        if c & 0x08:  # polyline: up to the end mark
            j = i + 1
            while j < len(words):
                if (words[j] & 0xF000F000) == 0x50005000 and j > i + 2:
                    return j - i + 1
                j += 1
            return None
        return 3 if not c & 0x10 else 4
    if 0x60 <= c <= 0x7F:
        return 2 + (1 if c & 0x04 else 0) + (1 if (c >> 3) & 3 == 0 else 0)
    if 0x80 <= c <= 0x9F:
        return 4
    if 0xA0 <= c <= 0xBF:
        if i + 2 >= len(words):
            return None
        w, h = words[i + 2] & 0xFFFF, words[i + 2] >> 16
        w = w or 0x400
        h = h or 0x200
        return 3 + (w * h + 1) // 2
    if 0xC0 <= c <= 0xDF:
        return 3
    return 1


def xy(w):
    x, y = w & 0x7FF, (w >> 16) & 0x7FF
    if x & 0x400:
        x -= 0x800
    if y & 0x400:
        y -= 0x800
    return f"{x},{y}"


def rgb(w):
    return f"#{w & 0xFF:02x}{(w >> 8) & 0xFF:02x}{(w >> 16) & 0xFF:02x}"


def uv(w):
    return f"{w & 0xFF},{(w >> 8) & 0xFF}"


def clut(w):
    c = w >> 16
    return f"clut={(c & 0x3F) * 16},{(c >> 6) & 0x1FF}"


def tpage(t):
    return (f"tpage={(t & 0xF) * 64},{((t >> 4) & 1) * 256} abr={(t >> 5) & 3} "
            f"tp={(t >> 7) & 3}")


def decode(cmd):
    """A line for the GP0 command cmd (its words)."""
    c = cmd[0] >> 24
    flags = lambda: (" semi" if c & 0x02 else "") + (" raw" if c & 0x01 else "")
    if c == 0x00:
        return "nop"
    if c == 0x01:
        return "cache clear"
    if c == 0x02:
        return f"fill {rgb(cmd[0])} at {xy(cmd[1])} size {cmd[2] & 0xFFFF}x{cmd[2] >> 16}"
    if 0x20 <= c <= 0x3F:
        n = 4 if c & 0x08 else 3
        tex, gour = c & 0x04, c & 0x10
        kind = "POLY_" + ("G" if gour else "F") + ("T" if tex else "") + str(n)
        i, cols, pts, uvs = 1, [rgb(cmd[0])], [], []
        page = cl = ""
        for v in range(n):
            if gour and v:
                cols.append(rgb(cmd[i]))
                i += 1
            pts.append(xy(cmd[i]))
            i += 1
            if tex:
                uvs.append(uv(cmd[i]))
                if v == 0:
                    cl = clut(cmd[i])
                if v == 1:
                    page = tpage(cmd[i] >> 16)
                i += 1
        line = f"{kind}{flags()} {' '.join(cols)} xy {' '.join(pts)}"
        if tex:
            line += f" uv {' '.join(uvs)} {page} {cl}"
        return line
    if 0x40 <= c <= 0x5F:
        gour = c & 0x10
        kind = "LINE_" + ("G" if gour else "F") + (" poly" if c & 0x08 else "")
        body = cmd[1:]
        if c & 0x08:
            body = body[:-1]
        parts, cols = [], [rgb(cmd[0])]
        i = 0
        while i < len(body):
            if gour and parts:
                cols.append(rgb(body[i]))
                i += 1
                if i >= len(body):
                    break
            parts.append(xy(body[i]))
            i += 1
        return f"{kind}{flags()} {' '.join(cols)} xy {' '.join(parts)}"
    if 0x60 <= c <= 0x7F:
        size = (c >> 3) & 3
        tex = c & 0x04
        i = 2
        line = f"SPRT{flags()} {rgb(cmd[0])} at {xy(cmd[1])}"
        if tex:
            line += f" uv {uv(cmd[2])} {clut(cmd[2])}"
            i = 3
        if size == 0:
            line += f" size {cmd[i] & 0xFFFF}x{cmd[i] >> 16}"
        else:
            line += f" size {(1, 8, 16)[size - 1]}"
        return ("TILE" + line[4:]) if not tex else line
    if 0x80 <= c <= 0x9F:
        return (f"copy {cmd[3] & 0xFFFF}x{cmd[3] >> 16} from {cmd[1] & 0xFFFF},{cmd[1] >> 16} "
                f"to {cmd[2] & 0xFFFF},{cmd[2] >> 16}")
    if 0xA0 <= c <= 0xBF:
        data = cmd[3:]
        h = 0
        for w in data:
            h = (h * 31 + w) & 0xFFFFFFFF
        return (f"load {cmd[2] & 0xFFFF}x{cmd[2] >> 16} at {cmd[1] & 0xFFFF},{cmd[1] >> 16} "
                f"data {h:08x}")
    if 0xC0 <= c <= 0xDF:
        return f"store {cmd[2] & 0xFFFF}x{cmd[2] >> 16} at {cmd[1] & 0xFFFF},{cmd[1] >> 16}"
    w = cmd[0]
    if c == 0xE1:
        return f"E1 {tpage(w & 0x1FF)} dither={(w >> 9) & 1} draw_display={(w >> 10) & 1}"
    if c == 0xE2:
        return (f"E2 texture window mask {(w & 0x1F) * 8},{((w >> 5) & 0x1F) * 8} "
                f"offset {((w >> 10) & 0x1F) * 8},{((w >> 15) & 0x1F) * 8}")
    if c == 0xE3:
        return f"E3 clip from {w & 0x3FF},{(w >> 10) & 0x3FF}"
    if c == 0xE4:
        return f"E4 clip to {w & 0x3FF},{(w >> 10) & 0x3FF}"
    if c == 0xE5:
        x, y = w & 0x7FF, (w >> 11) & 0x7FF
        x = x - 0x800 if x & 0x400 else x
        y = y - 0x800 if y & 0x400 else y
        return f"E5 offset {x},{y}"
    if c == 0xE6:
        return f"E6 mask set={w & 1} check={(w >> 1) & 1}"
    return f"GP0 {w:08x}"


def gp1(w):
    c = w >> 24
    if c == 0x03:
        return f"GP1 display {'off' if w & 1 else 'on'}"
    if c == 0x05:
        return f"GP1 display from {w & 0x3FF},{(w >> 10) & 0x1FF}"
    if c == 0x06:
        return f"GP1 horizontal {w & 0xFFF}-{(w >> 12) & 0xFFF}"
    if c == 0x07:
        return f"GP1 vertical {w & 0x3FF}-{(w >> 10) & 0x3FF}"
    if c == 0x08:
        return f"GP1 mode {w & 0xFFFFFF:02x}"
    return f"GP1 {w:08x}"


def commands(path):
    """(vblank, line) for each command of the dump at path."""
    vblank = -1
    pending = []
    for kind, words in packets(path):
        if kind == TRACE_BEGIN:
            vblank = 0
        elif kind == VSYNC:
            vblank += 1
        elif kind == GP1:
            for w in words:
                yield vblank, gp1(w)
        elif kind == GP0:
            pending.extend(words)
            i = 0
            while i < len(pending):
                n = gp0_length(pending, i)
                if n is None or i + n > len(pending):
                    break
                yield vblank, decode(pending[i:i + n])
                i += n
            pending = pending[i:]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="what", required=True)
    ls = sub.add_parser("list", help="the commands, one a line")
    ls.add_argument("dump")
    ls.add_argument("--vblank", type=int)
    df = sub.add_parser("diff", help="the commands that differ between two dumps")
    df.add_argument("a")
    df.add_argument("b")
    df.add_argument("--vblank", type=int, help="A's vblank (and B's, without --vblank-b)")
    df.add_argument("--vblank-b", type=int)
    df.add_argument("--context", type=int, default=2)
    args = ap.parse_args()

    if args.what == "list":
        for v, line in commands(args.dump):
            if args.vblank is None or v == args.vblank:
                print(f"{v:4} {line}")
        return

    vb = args.vblank_b if args.vblank_b is not None else args.vblank

    def lines(path, v):
        return [line + "\n" for n, line in commands(path) if v is None or n == v]

    a, b = lines(args.a, args.vblank), lines(args.b, vb)
    sys.stdout.writelines(difflib.unified_diff(a, b, args.a, args.b, n=args.context))


if __name__ == "__main__":
    main()

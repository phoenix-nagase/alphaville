#!/usr/bin/env python3
"""Checks --glyph-sheet (src/game/glyph_sheet.c, docs/hud-vector.md "Checking
the shapes"): the glyph-sheet test.

    tests/glyph_sheet.py WORK

WORK/output.txt is a run with --glyph-sheet WORK/glyph-sheet.html and no
other option, and text=vector not set: the option reaches mission 1's
briefing and flight itself and gives the shapes whatever the setting. The
page must have a row for each shape, 286 of the HUD and 446 of the menus,
each with its id (unique), three pictures of the same size (the game's
sprite, the shape, the two over one another) as PNGs in data: URIs, a
checkbox and a note; a button that copies the marked rows; and nothing
asked for from elsewhere. The page holds the disc's pictures: it stays in
WORK.
"""

import base64
import os
import re
import struct
import sys

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def png_size(data):
    if data[:8] != b"\x89PNG\r\n\x1a\n" or data[12:16] != b"IHDR":
        return None
    return struct.unpack(">II", data[16:24])


def main():
    work = sys.argv[-1]
    out = open(os.path.join(work, "output.txt")).read()
    written = re.search(r"glyph sheet: (\d+) rows of the HUD and (\d+) of the menus written", out)
    check(written is not None and written.groups() == ("286", "446"),
          "the sheet written, %s rows of the HUD and %s of the menus"
          % (written.groups() if written else ("no", "no")))
    path = os.path.join(work, "glyph-sheet.html")
    if not os.path.exists(path):
        check(False, "the sheet in the test's folder")
        sys.exit(1)
    page = open(path, encoding="utf-8").read()

    rows = re.findall(r'<div class="row" data-page="(\w+)" data-id="([^"]*)">(.*?)</div>\n', page, re.S)
    hud = [r for r in rows if r[0] == "hud"]
    menus = [r for r in rows if r[0] == "menu"]
    check(len(hud) == 286 and len(menus) == 446, "rows: %d of the HUD, %d of the menus" % (len(hud), len(menus)))
    check(len(set(r[1] for r in rows)) == len(rows), "every row's id its own")
    groups = sorted(set(r[1].rsplit(":", 1)[0] for r in rows))
    check(all(g in groups for g in ("hud:digits", "hud:letters", "hud:words", "hud:ladder", "hud:compass",
                                    "hud:warnings", "hud:radio", "menu:0", "menu:1", "menu:2", "menu:3",
                                    "menu:4")),
          "the groups: %s" % ", ".join(groups))

    three = 0
    for r in rows:
        images = re.findall(r'<img alt="(\w+)" width="(\d+)" height="(\d+)" src="data:image/png;base64,([^"]*)"',
                            r[2])
        sizes = [png_size(base64.b64decode(i[3])) for i in images]
        if (len(images) == 3 and [i[0] for i in images] == ["game", "vector", "overlay"]
                and all(s == (int(images[0][1]), int(images[0][2])) for s in sizes)
                and 'type="checkbox"' in r[2] and 'class="note"' in r[2]):
            three += 1
    check(three == len(rows) and rows, "every row has its three pictures, a checkbox and a note (%d of %d)"
          % (three, len(rows)))

    check('id="copy"' in page and "navigator.clipboard" in page and "execCommand('copy')" in page,
          "a button that copies the marked rows, with a fallback")
    external = re.findall(r'(?:src|href)="(?!data:|#)[^"]*"|<link\b|@import|url\(', page)
    check(not external, "nothing asked for from elsewhere (%s)" % (external[:3] or "none"))
    check("prefers-color-scheme:dark" in page, "light and dark")

    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

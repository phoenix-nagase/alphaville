#!/usr/bin/env python3
"""Checks a release's runs (docs/architecture.md, "Every release in one
binary"): tests/CMakeLists.txt, the release-* tests, one set for each of
the six releases, each on its own disc (tests/run.cmake, DISC).

From what a development build prints:
- every run: the disc taken for the release it is (`release R (...)`), at
  its rate: 60 frames a second, 50 for Europe, France and Germany;
- title: the title's menu reached from the boot; in Japan's two releases
  the captions under its menu drawn from the port's Kanji ROM (the
  Shinonome font, src/game/kanji.h): glyphs given and nearly all of them
  with dots (a caption's spaces have none), none in the others;
- fly N: mission N flown at once in a 16:9 window with widescreen=on, its
  flight with columns at the sides, won, the state log said (`--log
  state`, every 30 of the game's frames, in order);
- save: a save written at the title (`--save-title`) in the run before,
  then read back at the next boot and written again the same: each time
  the release's own file, under its own name on the card
  (BASLUS-00404ACECMBT2 and the like), and the other releases' files on
  the card (put there by `prepare`, bytes that are no save) neither read
  nor changed. Japan's two releases are one game on the card, as on the
  console: the same name.

    tests/releases.py title|fly N|save RELEASE WORK
    tests/releases.py prepare RELEASE PREFS
"""

import os
import re
import sys

# The release, its rate, and its file on the memory card.
RELEASES = {
    "usa": (60, "BASLUS-00404ACECMBT2"),
    "eur": (50, "BESCES-00699ACECMBT2"),
    "fra": (50, "BESCES-00901ACECMBT2"),
    "ger": (50, "BESCES-00902ACECMBT2"),
    "jpn": (60, "BISLPS-00830ACECMBT2"),
    "jpn1": (60, "BISLPS-00830ACECMBT2"),
}

RELEASE = re.compile(r"alphaville: release (\w+) \(([^)]*)\), (\S+), (\d+) frames a second")
VIEW = re.compile(r"view: program (\d+) mode (-?\d+) display (\d+)x(\d+) margins (\d+) rows (\d+) menus (\d)")
STATE = re.compile(r"alphaville: state: frame (\d+): ([0-9a-f]{8})")
CARD = re.compile(r"alphaville: card (\d): (read|wrote) (\S+), (\d+) blocks: (-?\d+)")
KANJI = re.compile(r"the Kanji ROM's glyphs: (\d+) given, (\d+) with dots")
SAVED = re.compile(r"the save written at the title: status (-?\d+), digest ([0-9a-f]+)")

failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def others(release):
    """The other releases' card files, and what `prepare` puts in each."""
    own = RELEASES[release][1]
    names = sorted(set(n for _, n in RELEASES.values()) - {own})
    return {n: (n.encode() * 8192)[:8192] for n in names}


def prepare(release, prefs):
    card = os.path.join(prefs, "card1")
    os.makedirs(card, exist_ok=True)
    for name, data in others(release).items():
        with open(os.path.join(card, name), "wb") as f:
            f.write(data)


def read(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        return f.read()


def release_said(release, out, where):
    rate = RELEASES[release][0]
    said = RELEASE.findall(out)
    check(len(said) == 1 and said[0][0] == release and int(said[0][3]) == rate,
          "%s: the disc taken as %s, %d frames a second (%s)" % (where, release, rate, said))


def title(release, work):
    out = read(os.path.join(work, "output.txt"))
    release_said(release, out, "the run")
    check("extras: at the title's menu" in out, "the title's menu reached")
    kanji = KANJI.search(out)
    given, dotted = (int(kanji.group(1)), int(kanji.group(2))) if kanji else (-1, -1)
    if release.startswith("jpn"):
        check(given >= 100 and dotted >= given * 0.95,
              "the menu's captions drawn from the Kanji ROM's glyphs: %d given, %d with dots" % (given, dotted))
    else:
        check(given == 0, "no Kanji ROM glyphs asked for (%d)" % given)


def fly(release, n, work):
    out = read(os.path.join(work, "output.txt"))
    release_said(release, out, "the run")
    check(("mission %d flies" % n) in out and ("mission %d ends as won" % n) in out,
          "mission %d flown at once and won" % n)
    flight = [tuple(int(v) for v in m) for m in VIEW.findall(out) if m[0] == "1" and m[1] == "4"]
    check(bool(flight) and all(v[4] > 0 and v[5] == 0 for v in flight),
          "the flight in 16:9 with columns at the sides (%s)" % sorted(set(v[4] for v in flight)))
    frames = [int(f) for f, _ in STATE.findall(out)]
    check(len(frames) >= 3 and all(f % 30 == 0 for f in frames) and frames == sorted(frames),
          "the state log said, every 30 frames, in order (%d lines)" % len(frames))


def save(release, work):
    own = RELEASES[release][1]
    before = read(os.path.join(work, "before.txt"))
    out = read(os.path.join(work, "output.txt"))
    release_said(release, before, "the run before")
    release_said(release, out, "the run")
    first = CARD.findall(before)
    second = CARD.findall(out)
    check([(c[1], c[2], c[4]) for c in first] == [("wrote", own, "0")],
          "the run before: its own file %s written, nothing read (%s)" % (own, first))
    reads = [c for c in second if c[1] == "read"]
    writes = [c for c in second if c[1] == "wrote"]
    check(bool(reads) and all(c[2] == own and c[4] == "0" for c in reads),
          "the next boot read back its own file, and no other (%s)" % sorted(set(c[2] for c in reads)))
    check(bool(writes) and all(c[2] == own and c[4] == "0" for c in writes),
          "and wrote its own file again (%s)" % sorted(set(c[2] for c in writes)))
    a, b = SAVED.findall(before), SAVED.findall(out)
    check(bool(a) and bool(b) and a[-1] == b[-1] and a[-1][0] == "0",
          "the save read back the same as written (%s, %s)" % (a[-1:] or None, b[-1:] or None))
    card = os.path.join(work, "prefs", "card1")
    for name, data in others(release).items():
        path = os.path.join(card, name)
        same = os.path.exists(path) and open(path, "rb").read() == data
        check(same, "another release's file %s left as it was" % name)


def main():
    what, release = sys.argv[1], sys.argv[-2]
    if release not in RELEASES:
        sys.exit("releases: no release " + release)
    if what == "prepare":
        prepare(release, sys.argv[-1])
        return
    work = sys.argv[-1]
    if what == "title":
        title(release, work)
    elif what == "fly":
        fly(release, int(sys.argv[2]), work)
    elif what == "save":
        save(release, work)
    else:
        sys.exit("releases: what is " + what)
    if failures:
        sys.exit("releases: %d failed" % len(failures))


if __name__ == "__main__":
    main()

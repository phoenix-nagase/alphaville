"""The release's rates, from what a development build prints when it takes
the disc (`release R (...), CODE, N frames a second`): its vertical blanks
a second, 60, or 50 for Europe, France and Germany, and the game's steps,
half that (docs/architecture.md, "Every release in one binary"). For the
checks of tests/ that time things by them; 60 and 30 when the line is not
there."""

import re

RELEASE = re.compile(r"alphaville: release (\w+) \([^)]*\), \S+, (\d+) frames a second")


def vblanks(text):
    m = RELEASE.search(text)
    return int(m.group(2)) if m else 60


def steps(text):
    return vblanks(text) // 2

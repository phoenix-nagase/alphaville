#!/usr/bin/env python3
"""Lists the locals the game's C may read before setting and the results it
may leave unset: every game unit in a build's compile_commands.json (those
compiled with a prelude, the port's or the survey's) run through
clang -fsyntax-only with the unit's own flags, its -w and other warnings
taken away, and only -Wuninitialized, -Wsometimes-uninitialized,
-Wconditional-uninitialized, -Wreturn-type and -Wreturn-mismatch on. Each is
a value that differs from platform to platform (what a register or a stack
slot held before) unless the code gives it one: Bellissima's UNSET_INIT,
FELL_OFF and RETURN_UNSET (docs/architecture.md, "Memory the game reads
before writing"). Exits 1 on any; CI's Checks job runs it. Needs clang (the
build's own compiler).

    tools/game_warnings.py BUILD [--notes]

--notes prints clang's notes too (where each local is declared).
"""

import json
import os
import re
import shlex
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

WARNINGS = ["-Wno-unknown-warning-option", "-Wuninitialized", "-Wsometimes-uninitialized", "-Wconditional-uninitialized", "-Wreturn-type",
            "-Wreturn-mismatch"]


def command_of(entry):
    args = entry.get("arguments") or shlex.split(entry["command"])
    if not any(a == "prelude.h" or a.endswith("/prelude.h") or a.endswith("prelude.h") for a in args):
        return None
    out = []
    skip = False
    for a in args:
        if skip:
            skip = False
            continue
        if a == "-o":
            skip = True
            continue
        if a in ("-c", "-w") or a.startswith("-W") or a.startswith("-fsanitize"):
            continue
        out.append(a)
    if os.path.basename(out[0]) in ("ccache", "sccache"):
        out = out[1:]
    return out + ["-fsyntax-only", "-Wno-everything"] + WARNINGS


def run(entry):
    cmd = command_of(entry)
    if cmd is None:
        return []
    r = subprocess.run(cmd, cwd=entry["directory"], capture_output=True, text=True)
    return r.stderr.splitlines()


def main():
    build = sys.argv[1]
    notes = "--notes" in sys.argv
    entries = json.load(open(os.path.join(build, "compile_commands.json")))
    seen = set()
    found = []
    with ThreadPoolExecutor(os.cpu_count() or 4) as pool:
        for lines in pool.map(run, entries):
            for line in lines:
                m = re.match(r"(.*?):(\d+):(\d+): (warning|note): (.*)", line)
                if not m:
                    continue
                path = os.path.relpath(os.path.realpath(m.group(1)), os.path.realpath(os.path.join(build, "..")))
                text = f"{path}:{m.group(2)}: {m.group(5)}"
                if m.group(4) == "note" and not notes:
                    continue
                if text not in seen:
                    seen.add(text)
                    found.append(text)
    for t in found:
        print(t)
    warnings = [t for t in found if "[-W" in t]
    print(f"game_warnings: {len(warnings)}")
    sys.exit(1 if warnings else 0)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""The console's sizes in the game's heap allocations, measured by the
console's compiler: src/game/console_sizes.txt, which cmake/Game.cmake reads.

The game takes its records from its heap (sys_heap_alloc), many by a size
written with sizeof: `n * sizeof(DispSlot)`. On a host a record that holds
a pointer is larger, so the same blocks take more of the heap than on the
console, and the game reads how much is left (the replay's length,
flt_init). The build counts each such block at its console size as well
(docs/architecture.md, "The heap at the console's sizes"): the same
expression with each `sizeof(TYPE)`, and each macro the port gives another
value (SKY_BAND_PRIMS), replaced by the number this file gives.

This finds every allocation in Bellissima's units whose size has a sizeof
or a macro in capitals, and measures each with clang for the console's
processor (mipsel, as Bellissima's own syntax check does), with the unit's
own headers, for every release. A size that differs between the releases
is an error (the table has one number each).

    tools/console_sizes.py [--bellissima extern/bellissima] [--check]

--check writes nothing and fails when the table is not what it would
write (the `console-sizes` test).
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TABLE = os.path.join(HERE, "..", "src", "game", "console_sizes.txt")
RELEASES = ["usa", "eur", "fra", "ger", "jpn", "jpn1"]
# Each program's folder of C in Bellissima (cmake/Game.cmake, GAME_<program>_SRC).
PROGRAMS = {"boot": "src", "dat00": "src/dat00", "dat01": "src/dat01"}
CALL = re.compile(r"sys_heap_alloc\(([^;\n]*)\);")
SIZEOF = re.compile(r"sizeof\(([^()]*)\)")
CAPS = re.compile(r"\b[A-Z][A-Z0-9_]*\b(?!\s*\()")


def key_of_type(t):
    # One space between words, none before a star: `unsigned char*`
    # (cmake/Game.cmake writes its keys the same way).
    return "sizeof(%s)" % re.sub(r"\s+", " ", t).strip().replace(" *", "*")


def wanted(bellissima):
    """{unit: (its #include lines, {key: C expression})}"""
    out = {}
    for program, where in PROGRAMS.items():
        folder = os.path.join(bellissima, where)
        for name in sorted(os.listdir(folder)):
            if not name.endswith(".c"):
                continue
            text = open(os.path.join(folder, name), errors="replace").read()
            found = {}
            for m in CALL.finditer(text):
                e = m.group(1)
                for t in SIZEOF.findall(e):
                    found[key_of_type(t)] = "sizeof(%s)" % t
                for c in CAPS.findall(SIZEOF.sub("", e)):
                    found[c] = c
            if found:
                includes = [l for l in text.split("\n") if l.startswith("#include")]
                out[os.path.join(where, name)] = (includes, found)
    return out


def measure(bellissima, release, units):
    sizes = {}
    for unit, (includes, found) in units.items():
        keys = sorted(found)
        lines = list(includes)
        for i, k in enumerate(keys):
            # A macro the headers do not define (the unit's own) is not measured.
            guard = k.startswith("sizeof(")
            lines += ([] if guard else ["#ifdef " + k]) + \
                ["char alphaville_probe_%d[%s];" % (i, found[k])] + ([] if guard else ["#endif"])
        with tempfile.NamedTemporaryFile("w", suffix=".c", delete=False) as f:
            f.write("\n".join(lines) + "\n")
            probe = f.name
        try:
            r = subprocess.run(
                ["clang", "--target=mipsel-unknown-none-elf", "-std=gnu89", "-Wno-everything",
                 "-I", os.path.join(bellissima, "include"), "-I", os.path.join(bellissima, os.path.dirname(unit)),
                 "-D__GNUC__=2", "-DREGION_%s" % release.upper(), "-S", "-emit-llvm", "-o", "-", probe],
                capture_output=True, text=True)
        finally:
            os.unlink(probe)
        if r.returncode != 0:
            sys.exit("console_sizes: %s for %s does not compile:\n%s" % (unit, release, r.stderr[-2000:]))
        got = dict((int(i), int(n)) for i, n in
                   re.findall(r"@alphaville_probe_(\d+) = \w+ (?:global )?\[(\d+) x i8\]", r.stdout))
        for i, k in enumerate(keys):
            if i not in got:
                if not k.startswith("sizeof("):
                    continue
                sys.exit("console_sizes: no size for %s in %s" % (k, unit))
            if k in sizes and sizes[k] != got[i]:
                sys.exit("console_sizes: %s is %d in one unit, %d in %s" % (k, sizes[k], got[i], unit))
            sizes[k] = got[i]
    return sizes


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--bellissima", default=os.path.join(HERE, "..", "extern", "bellissima"))
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    units = wanted(a.bellissima)
    table = None
    for release in RELEASES:
        sizes = measure(a.bellissima, release, units)
        if table is None:
            table = sizes
        elif sizes != table:
            diff = sorted(k for k in set(sizes) | set(table) if sizes.get(k) != table.get(k))
            sys.exit("console_sizes: %s differ in %s: %s" % (", ".join(diff), release, RELEASES[0]))
    text = ("# The console's sizes in the game's heap allocations (sizeof, and the\n"
            "# macros in capitals), measured with the console's compiler: written by\n"
            "# tools/console_sizes.py, read by cmake/Game.cmake.\n" +
            "".join("%s %d\n" % (k, table[k]) for k in sorted(table)))
    old = open(TABLE).read() if os.path.exists(TABLE) else ""
    if a.check:
        if old != text:
            sys.exit("console_sizes: src/game/console_sizes.txt is not current: run tools/console_sizes.py")
        print("console_sizes: %d sizes current" % len(table))
        return
    open(TABLE, "w").write(text)
    print("console_sizes: %d sizes written" % len(table))


main()

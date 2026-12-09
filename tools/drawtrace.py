#!/usr/bin/env python3
"""Name what the flight's drawing writes (docs/refresh-rate.md, step 1).

    tools/drawtrace.py OUTPUT EXECUTABLE [--psycross LIB]

OUTPUT is what a development build printed with --trace-draw: the ranges
of the game's memory (the arena, the executable's data) that changed
between the start and the end of flt_draw in any of the frames traced, as
offsets in it, the offset of sys_frame_count, and each block the game took
from its heap (sys_heap_alloc) with the function that took it. EXECUTABLE
is that build's alphaville, whose symbols (nm) name the ranges. Each symbol
or heap block the drawing changed is printed once, with how many of its
bytes changed and whose it is: PsyCross's (its library, --psycross, by
default beside the executable) or the game's and the port's.
"""

import argparse
import bisect
import os
import re
import subprocess
import sys

TRACE = re.compile(r"draw-trace: (\d+) (\d+)$")
HEAP = re.compile(r"draw-trace: heap (\d+) (\d+) (-?\d+)$")
REFERENCE = re.compile(r"draw-trace: (\d+) updates, reference sys_frame_count (\d+)")


def symbols(path, kinds="dDbBsS"):
    """The symbols of those kinds nm finds in path, (address, name), by address."""
    out = subprocess.run(["nm", "-n", path], capture_output=True, text=True, check=True).stdout
    got = []
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[1] in kinds:
            got.append((int(parts[0], 16), parts[2]))
    return got


def containing(syms, addr):
    i = bisect.bisect_right([a for a, _ in syms], addr) - 1
    return syms[i][1].lstrip("_") if i >= 0 else "?"


def defined(path):
    """The names of the data symbols a library defines."""
    out = subprocess.run(["nm", path], capture_output=True, text=True).stdout
    return {p[2] for p in (l.split() for l in out.splitlines()) if len(p) == 3 and p[1] in "dDbBsS"}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("output")
    ap.add_argument("executable")
    ap.add_argument("--psycross")
    args = ap.parse_args()

    ranges, updates, ref, heap = [], 0, None, []
    for line in open(args.output, errors="replace"):
        m = HEAP.search(line)
        if m:
            heap.append(tuple(int(x) for x in m.groups()))
            continue
        m = REFERENCE.search(line)
        if m:
            updates, ref = int(m.group(1)), int(m.group(2))
            continue
        m = TRACE.search(line)
        if m:
            ranges.append((int(m.group(1)), int(m.group(2))))
    if ref is None:
        sys.exit("drawtrace: no --trace-draw output in " + args.output)

    syms = symbols(args.executable)
    by_name = {name: addr for addr, name in syms}
    name = "_sys_frame_count" if "_sys_frame_count" in by_name else "sys_frame_count"
    base = by_name[name] - ref
    addrs = [a for a, _ in syms]
    lib = args.psycross or os.path.join(os.path.dirname(args.executable), "libpsycross.a")
    psycross = defined(lib) if os.path.exists(lib) else set()

    code = symbols(args.executable, "tT")
    alloc_at = next(a for a, n in code if n.lstrip("_") == "sys_heap_alloc")

    def heap_name(off):
        """The last block taken from the heap that holds off, by its taker."""
        for start, size, caller in reversed(heap):
            if start <= off < start + size:
                return f"heap {containing(code, alloc_at + caller)} ({size} bytes)"
        return None

    changed = {}
    for off, size in ranges:
        if heap:
            for k in range(size):
                h = heap_name(off + k)
                if h:
                    changed[h] = changed.get(h, 0) + 1
            if all(heap_name(off + k) for k in range(size)):
                continue
        a = base + off
        while size > 0:
            i = bisect.bisect_right(addrs, a) - 1
            end = addrs[i + 1] if i + 1 < len(addrs) else a + size
            sym = syms[i][1] if i >= 0 else "?"
            n = min(size, end - a)
            changed[sym] = changed.get(sym, 0) + n
            a += n
            size -= n

    print(f"{len(changed)} symbols changed by the drawing, over {updates} updates")
    for sym in sorted(changed, key=lambda s: (s in psycross, s.lstrip("_"))):
        who = "psycross" if sym in psycross else "game/port"
        print(f"{who:9} {changed[sym]:8} {sym.lstrip('_')}")


if __name__ == "__main__":
    main()

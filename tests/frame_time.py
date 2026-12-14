#!/usr/bin/env python3
"""Prints what a frame costs (docs/native-3d.md, "Frame cost"): the
frame-time tests, tests/CMakeLists.txt. A scene of a few seconds in a
1280x960 window, its frames timed (--frame-times), twice: with the default
settings (WORK/output.txt) and with the picture's extras off
(WORK/baseline.txt: mipmapping=off, depthbuffer=off, msaa=off, thinlines=off,
as filtering and dither are by default). The medians of each frame's wall time, the main thread's
CPU time and the GPU's are printed; there is no limit, the times being the
host's and whatever else it runs. Fails only when a run gives none.

    tests/frame_time.py WORK
"""

import os
import re
import sys

LINE = re.compile(r"frame times at (\d+x\d+), (\d+) frames: (.*)")


def times(path):
    with open(path) as f:
        for line in f:
            m = LINE.search(line)
            if m:
                return m.group(1), int(m.group(2)), m.group(3).strip()
    return None


def main():
    work = sys.argv[1]
    ok = True
    for name, file in (("default", "output.txt"), ("extras off", "baseline.txt")):
        t = times(os.path.join(work, file))
        if not t or t[1] == 0:
            print("frame-time: %s: no frames timed (%s)" % (name, file))
            ok = False
            continue
        print("frame-time: %s at %s, %d frames:%s" % (name, t[0], t[1], " " + t[2]))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

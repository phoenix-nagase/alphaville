#!/usr/bin/env python3
"""Starts the development game as a test does, on a disc image that is not
the game's, which needs no disc: tests/CMakeLists.txt, the disc-refused
test.

    tests/disc_refused.py GAME WORK

The image is made in WORK, in a folder whose name has spaces and
parentheses as a player's has ("Ace Combat 2 (USA).cue"): a cue sheet and
its raw MODE2/2352 track, 17 sectors, the 16th a CD-ROM file system's
volume descriptor of another volume. The game runs as tests/run.cmake runs
it (--fast --disc IMAGE, its settings folder ALPHAVILLE_PREFS, given with
forward slashes as CMake gives it, the output read from pipes) and must get
as far as the image: open the log in that folder, take the options, read
the image through its cue sheet, and refuse it by its volume's name, on
the standard error and in the log, then end with 1, not crash.
"""

import os
import subprocess
import sys

VOLUME = "NOT_THE_GAME"
SECTOR = 2352


def bcd(n):
    return (n // 10) * 16 + n % 10


def sector(lba, data):
    # sync, header (the position from 00:02:00, mode 2), Form 1's
    # sub-header twice, the data, then EDC and ECC left 0
    minute, rest = divmod(lba + 150, 75 * 60)
    second, frame = divmod(rest, 75)
    head = b"\x00" + b"\xff" * 10 + b"\x00" + bytes([bcd(minute), bcd(second), bcd(frame), 2])
    sub = bytes([0, 0, 8, 0]) * 2
    raw = head + sub + data.ljust(2048, b"\x00")
    return raw.ljust(SECTOR, b"\x00")


def image(folder):
    pvd = bytearray(2048)
    pvd[0] = 1
    pvd[1:6] = b"CD001"
    pvd[6] = 1
    pvd[8:40] = b" " * 32
    pvd[40:72] = VOLUME.encode().ljust(32)
    track = b"".join(sector(i, bytes(pvd) if i == 16 else b"") for i in range(17))
    name = "Not the game (USA)"
    with open(os.path.join(folder, name + ".bin"), "wb") as f:
        f.write(track)
    cue = os.path.join(folder, name + ".cue")
    with open(cue, "w") as f:
        f.write('FILE "%s.bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n' % name)
    return cue


def main():
    game, work = sys.argv[1], sys.argv[2]
    folder = os.path.join(work, "a disc (USA)")
    os.makedirs(folder, exist_ok=True)
    cue = image(folder)
    prefs = os.path.join(work, "prefs").replace("\\", "/")
    log = os.path.join(work, "prefs", "Alphaville.log")
    if os.path.exists(log):
        os.remove(log)
    env = dict(os.environ, ALPHAVILLE_PREFS=prefs)

    run = subprocess.run([game, "--fast", "--disc", cue], env=env, stdout=subprocess.PIPE,
                         stderr=subprocess.PIPE, timeout=120)
    out = run.stdout.decode(errors="replace") + run.stderr.decode(errors="replace")
    print(out)
    want = 'is not Ace Combat 2: its volume is "%s"' % VOLUME
    failed = 0
    # 0xc0000409 and the like are negative or past 255; a signal negative
    if run.returncode != 1:
        print("disc-refused: the game ended with %d (0x%x), not 1" % (run.returncode, run.returncode & 0xFFFFFFFF))
        failed += 1
    if want not in run.stderr.decode(errors="replace"):
        print("disc-refused: the standard error does not say the image %s" % want)
        failed += 1
    if "crashed" in out or "AddressSanitizer" in out or "runtime error: " in out:
        print("disc-refused: a crash or a memory error")
        failed += 1
    text = open(log, errors="replace").read() if os.path.exists(log) else ""
    if want not in text:
        print("disc-refused: the log (%s) does not say the image %s" % (log, want))
        failed += 1
    if failed:
        sys.exit(1)
    print("disc-refused: the image opened through its cue sheet and refused by its volume, "
          "on the standard error and in the log; the game ended with 1")


if __name__ == "__main__":
    main()

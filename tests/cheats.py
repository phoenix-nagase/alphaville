"""Exercise the Cheats tab through ImGui with the game's own card and flight."""

from pathlib import Path
import re
import struct
import sys

from releases import RELEASES, SAVED


def check(ok, message):
    if not ok:
        sys.exit("cheats: " + message)


def checksum(data, begin, size):
    end = begin + size - 4
    struct.pack_into("<I", data, end, sum(data[begin:end]))


def save(work, release):
    draft = release == "draft"
    if draft:
        release = "usa"
    path = work / "prefs" / "card1" / RELEASES[release][1]
    backup = path.with_suffix(".bak")
    check(backup.exists() != draft, "premature backup" if draft else "missing backup")
    expected = bytearray((path if draft else backup).read_bytes())
    check(len(expected) == 8192, "original is not one block")
    digest = 2166136261
    for byte in expected[:0x1bbc]:
        digest = ((digest ^ byte) * 16777619) & 0xffffffff
    writes = SAVED.findall((work / "output.txt").read_text(errors="replace"))
    check(writes and writes[0] == ("0", "%08x" % digest), "file differs from the game's original records")
    if draft:
        return

    # Construct the entire expected block independently, including both
    # backups. Every other byte (other slots, settings, padding) must match.
    for mission in range(1, 34):
        if mission not in (14, 18, 20):
            expected[0x200 + mission - 1] |= 1
    expected[0x401] |= 3
    for i in range(24):
        pos = 0x3d0 + i * 2
        if struct.unpack_from("<h", expected, pos)[0] < -1:
            struct.pack_into("<h", expected, pos, -1)
    checksum(expected, 0x200, 0x360)
    struct.pack_into("<I", expected, 0x568, 9999990)
    expected[0x580:0x5a0] = bytes([1] * 32)
    expected[0x5a0:0x5b0] = bytes(16)
    checksum(expected, 0x560, 0x21c)
    expected[0x1640:0x19a0] = expected[0x200:0x560]
    expected[0x19a0:0x1bbc] = expected[0x560:0x77c]
    check(path.read_bytes() == expected, "unexpected card contents after confirmation")


def flight(work):
    log = (work / "output.txt").read_text(errors="replace")
    samples = [tuple(map(int, row)) for row in re.findall(
        r"supplies: frame (\d+) hp (-?\d+) fuel (\d+) missiles (\d+) flying (-?\d+)", log)]
    check(samples and samples[-1][0] >= 480, "flight ended during the dive")
    check(max(row[4] for row in samples) > 4, "rapid fire did not exceed the rail limit")
    check(all(0 <= row[4] <= 16 for row in samples) and samples[-1][4] == 0, "missile count did not recover")
    check(all(row[3] == samples[0][3] for row in samples), "missile stock fell")
    check(all(row[2] == 4096 for row in samples if row[0] > 180), "fuel not full")
    check(all(row[1] == samples[0][1] for row in samples), "player took damage")


if __name__ == "__main__":
    if sys.argv[1] == "never-fail":
        log = (Path(sys.argv[2]) / "output.txt").read_text(errors="replace")
        check("cheats: Never fail on" in log, "Never fail was not enabled")
        heights = re.findall(r"player: frame \d+: place -?\d+ (-?\d+)", log)
        check(any(int(y) < -4500 * 2048 for y in heights), "did not cross mission 6's ceiling")
        check("event: banner 21:" in log, "missing mission accomplished banner")
    elif sys.argv[1] == "banner":
        log = (Path(sys.argv[2]) / "output.txt").read_text(errors="replace")
        before, _, after = log.partition("event: banner 21:")
        counts = re.findall(r"supplies: .* flying (\d+)", before)
        check(counts and int(counts[-1]) > 5, "too few missiles at mission end")
        check("hud: frame 380:" in after, "HUD stopped before the salvo expired")
    elif sys.argv[1] == "flight":
        flight(Path(sys.argv[2]))
    else:
        save(Path(sys.argv[2]), sys.argv[1])

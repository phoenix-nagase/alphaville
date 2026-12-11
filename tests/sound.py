#!/usr/bin/env python3
"""Checks the sound's resampling with the disc (src/platform/settings.c's resample;
PsyCross's PsyX_SPUSDL.cpp), by numbers, not by ear.

The sound-linear and sound-sinc tests: mission 9's flight, shooting
(tests/scripts/combat.txt), its music and its sounds written by
--audio-out, with resample=linear or sinc and again with the console's
(the baseline). The two runs are the same game (--log state) and as long;
their levels in bands of frequency, against the console's:

  - linear: more above 16 kHz (its images: the game's sounds play at 5 to
    22 kHz, the music at 37.8 kHz, and linear interpolation leaves copies of
    them above), and no less from 2 to 8 kHz (the Gaussian softens highs);
  - sinc: less above 16 kHz (nothing added above a sound's own rate), and
    more from 2 to 8 kHz (no softening).

    tests/sound.py linear|sinc WORK
    tests/sound.py FILE.wav ...    the band levels of each file, in dB
"""

import array
import cmath
import math
import os
import re
import sys
import wave

N = 4096
EDGES = [0, 2000, 5000, 8000, 11000, 16000, 22050]


def fft(a):
    """An in-place radix-2 FFT of a list of complex numbers."""
    n = len(a)
    j = 0
    for i in range(1, n):
        bit = n >> 1
        while j & bit:
            j ^= bit
            bit >>= 1
        j |= bit
        if i < j:
            a[i], a[j] = a[j], a[i]
    m = 2
    while m <= n:
        w = cmath.exp(-2j * math.pi / m)
        for k in range(0, n, m):
            wk = 1
            for t in range(m // 2):
                u = a[k + t]
                v = a[k + t + m // 2] * wk
                a[k + t] = u + v
                a[k + t + m // 2] = u - v
                wk *= w
        m <<= 1
    return a


def read(path):
    """A 16-bit stereo WAV's frames, left and right averaged."""
    w = wave.open(path)
    d = array.array("h", w.readframes(w.getnframes()))
    if sys.byteorder == "big":
        d.byteswap()
    return [(d[i] + d[i + 1]) / 2 for i in range(0, len(d), 2)]


def bands(x, every=4):
    """The mean level in each band of EDGES, in dB of a full-scale sine,
    over every fourth block of N frames (Hann-windowed)."""
    win = [0.5 - 0.5 * math.cos(2 * math.pi * i / N) for i in range(N)]
    power = [0.0] * (len(EDGES) - 1)
    blocks = 0
    for s in range(0, len(x) - N, N * every):
        spectrum = fft([complex(x[s + i] * win[i]) for i in range(N)])
        blocks += 1
        b = 0
        for k in range(1, N // 2):
            f = k * 44100 / N
            while f >= EDGES[b + 1]:
                b += 1
            power[b] += abs(spectrum[k]) ** 2
    full = (N * 32768 / 4) ** 2  # a full-scale sine's bin through the window
    return [10 * math.log10(p / max(1, blocks) / full + 1e-20) for p in power]


def band_text(levels):
    return " ".join(f"{EDGES[i] / 1000:g}-{EDGES[i + 1] / 1000:g} kHz {v:.1f}" for i, v in enumerate(levels))


failures = []


def check(ok, what):
    print(("ok: " if ok else "FAILED: ") + what)
    if not ok:
        failures.append(what)


def main():
    if all(a.endswith(".wav") for a in sys.argv[1:]) and len(sys.argv) > 1:
        for path in sys.argv[1:]:
            print(f"{path}: {band_text(bands(read(path)))}")
        return

    kind, work = sys.argv[1], sys.argv[2]
    out = open(os.path.join(work, "output.txt")).read()
    base = open(os.path.join(work, "baseline.txt")).read()
    state = re.findall(r"state: frame \d+: \w+", out)
    check(len(state) >= 20 and state == re.findall(r"state: frame \d+: \w+", base),
          f"the game the same with resample={kind} as with console ({len(state)} digests)")

    x = read(os.path.join(work, "sound.wav"))
    y = read(os.path.join(work, "baseline.wav"))
    check(len(x) == len(y) and len(x) > 44100 * 20, f"as long as the console's ({len(x)} and {len(y)} frames)")
    a, c = bands(x), bands(y)
    print(f"{kind}: {band_text(a)}")
    print(f"console: {band_text(c)}")
    loud = max(c)
    check(loud > -30, f"the flight's sound is there ({loud:.1f} dB in its loudest band)")
    mid = [a[i] - c[i] for i in (1, 2)]  # 2 to 8 kHz
    top = a[-1] - c[-1]  # 16 to 22.05 kHz
    if kind == "linear":
        check(top > 2, f"linear's images: {top:+.1f} dB above 16 kHz")
        check(min(mid) > -0.2, f"linear no softer from 2 to 8 kHz ({mid[0]:+.1f}, {mid[1]:+.1f} dB)")
    else:
        check(top < -2, f"the sinc adds nothing above: {top:+.1f} dB above 16 kHz")
        check(min(mid) > 0.5, f"the sinc not softened from 2 to 8 kHz ({mid[0]:+.1f}, {mid[1]:+.1f} dB)")

    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()

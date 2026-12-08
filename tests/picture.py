"""Where the console's 320x240 picture of a flight lies in a frame that --shots
wrote, for the tests that read frames (radar_edges.py, wide_edges.py).

The port keeps the picture to its shape (docs/architecture.md, "Widescreen"):
the console's 4:3, or, in a flight with the widescreen setting on, wider by
the margin that fills a wider window or taller by the rows that fill a taller
one, as PsyCross's GR_WideMargin and GR_TallMargin compute them, centred,
with black bars where it does not fill the window.
"""

import math

WIDTH, HEIGHT = 320, 240
MARGIN_MAX = 100000  # the renderer grows its room to fit (as far as the GPU allows)


def margin(w, h, wide=True):
    """The columns the wide view adds on each side of the display."""
    if not wide:
        return 0
    m = math.ceil((WIDTH * (w / h) * 0.75 - WIDTH) / 2)
    return max(0, min(MARGIN_MAX, m))


def rows(w, h, wide=True):
    """The rows the wide view adds above and below the display in a window
    taller than 4:3."""
    if not wide:
        return 0
    r = math.ceil((HEIGHT * (h / w) * 4 / 3 - HEIGHT) / 2)
    return max(0, min(MARGIN_MAX, r))


def place(w, h, wide=True):
    """A function from the console's (x, y), x from -margin to 320 + margin
    and y from -rows to 240 + rows, to the frame's pixel; and the margin."""
    m, r = margin(w, h, wide), rows(w, h, wide)
    aspect = 4 / 3 * ((WIDTH + 2 * m) / WIDTH) / ((HEIGHT + 2 * r) / HEIGHT)
    pw, ph = w, h
    if w > h * aspect:
        pw = round(h * aspect)
    else:
        ph = round(w / aspect)
    x0, y0 = (w - pw) // 2, (h - ph) // 2
    sx, sy = pw / (WIDTH + 2 * m), ph / (HEIGHT + 2 * r)

    def at(x, y):
        return int(x0 + (x + m) * sx), int(y0 + (y + r) * sy)

    return at, m

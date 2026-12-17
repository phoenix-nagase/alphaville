"""Check the HUD before and after each pause-menu toggle in Free Mission 1."""

from pathlib import Path
import sys

from picture import place
from radar_edges import kind, load


def damage_label(path):
    # The green DAMAGE label is clear of the pause menu.
    w, h, px = load(path)
    at, _ = place(w, h)
    x0, y0 = at(232, 177)
    x1, y1 = at(264, 183)
    green = sum(kind(px(x, y)) == "G" for x in range(x0, x1) for y in range(y0, y1))
    return green > (x1 - x0) * (y1 - y0) // 8


if __name__ == "__main__":
    shots = sorted((Path(sys.argv[1]) / "shots").glob("*.bmp"))
    # One frame per second, ending at 6 seconds (scripts/pause-hud.txt).
    visible = [damage_label(path) for path in shots[-3:]]
    if visible != [True, False, True]:
        sys.exit(f"Expected HUD on, off, on in the pause menu, got {visible}")

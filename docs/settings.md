# Settings

`alphaville.cfg`, in the player's folder (the [README](../README.md) lists
it for each system), holds the settings, a line `key=value` each. Edit it
while the game is closed; a line the port does not know is kept as it is.

Each setting but `disc` is an enhancement of one kind (the
[roadmap](roadmap.md#enhancements-by-kind)): graphics and quality of life
start on, fixes and gameplay changes off.

| Key | Kind | Values | What |
|---|---|---|---|
| `disc` | | a path | the disc image, remembered the first time it is given |
| `textures` | graphics | `perspective` (the default), `console` | how textures lie on polygons: `perspective` as on a surface seen at an angle; `console` across the screen, as the console draws them, sliding and bending on large polygons up close. Perspective needs `vertices=precise` |
| `widescreen` | graphics | `on` (the default), `off` | `on` fills the window in the flight, whatever its shape: wider than 4:3, more of the world at the sides; narrower, square or tall, the console's width kept and more above and below. `off` keeps the console's 4:3 with black bars, as every other screen |
| `hud` | graphics | `center` (the default), `edges` | in a window that is not 4:3, `edges` puts the HUD's corners in the window's: the fuel at the top left, the radar and the map at the bottom left, the damage display, the missiles and the time at the bottom right; the speed, altitude, heading and sight stay in the middle. `center` keeps the whole HUD around the console's 320 by 240 |
| `vertices` | graphics | `precise` (the default), `console` | where polygons are drawn: `precise` where the 3D was projected, between the console's pixels, so the scene holds still and its edges are smooth when the window is larger than the console's 320x240; `console` at whole pixels of 320x240, as the console draws them, with its wobbling polygons |

For example, to keep the console's look:

```
disc=/path/to/Ace Combat 2 (USA).cue
textures=console
vertices=console
widescreen=off
```

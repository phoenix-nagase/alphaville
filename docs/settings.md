# Settings

`alphaville.cfg`, in the player's folder (the [README](../README.md) lists
it for each system), holds the settings, a line `key=value` each. Edit it
while the game is closed; a line the port does not know is kept as it is.

Each setting but `disc` is an enhancement of one kind (the
[roadmap](roadmap.md#enhancement-kinds)): graphics and quality of life
start on, fixes and gameplay changes off.

| Key | Kind | Values | What |
|---|---|---|---|
| `disc` | | a path | the disc image, remembered the first time it is given |
| `textures` | graphics | `perspective` (the default), `console` | how textures lie on polygons: `perspective` as on a surface seen at an angle; `console` across the screen, as the console draws them, sliding and bending on large polygons up close. Perspective needs `vertices=native` or `precise`; with `console` here, `vertices=native` draws as `precise`, the game's polygons, since what the GPU draws in 3D is always in perspective |
| `widescreen` | graphics | `on` (the default), `off` | `on` fills the window in the flight, whatever its shape: wider than 4:3, more of the world at the sides; narrower, square or tall, the console's width kept and more above and below. `off` keeps the console's 4:3 with black bars, as every other screen |
| `hud` | graphics | `center` (the default), `edges` | in a window that is not 4:3, `edges` puts the HUD's corners in the window's: the fuel at the top left, the radar and the map at the bottom left, the damage display, the missiles and the time at the bottom right; the speed, altitude, heading and sight stay in the middle. `center` keeps the whole HUD around the console's 320 by 240 |
| `model` | graphics | `original` (the default), `replay` | the player's aircraft seen from behind it. `original` is the game's own model for that view, made to be seen from behind: its ailerons, elevators and airbrakes move with the controls and it is lit by the sun, but it has no faces below or ahead of it (turning the view there, the far side's faces are drawn from their backs to fill the gaps). `replay` is its whole model, as the replays and the enemies flying it are drawn: complete from every side, with fixed shading and no moving parts. Either is kept the whole flight, the view turned or not; the replays draw the whole model with both, as on the console. Unlike the other graphics settings it starts as the console's, each being better at something |
| `framerate` | graphics | `console` (the default), `display` | the flight's frames, its replay's and the title's demo's. `console` draws one for each of the game's, 30 a second, as the console does; `display` draws as many as the display shows (60, 120, 144 a second or more), between the game's, whose logic keeps its own 30. The camera, the aircraft, the missiles, the gun's rounds, the debris, the smoke, the explosions and the ground's scroll move between the game's frames; so do the HUD's target boxes, pitch ladder, tapes and radar; its text and numbers still change at its 30 a second ([to come](refresh-rate.md)). The picture is one of the game's frames (a 30th of a second) behind, as interpolation needs |
| `logic` | graphics | `console` (the default), `display` | in the works for 0.6 ([roadmap](roadmap.md)): the flight's logic stepped once for each frame the display shows, not 30 times a second. So far the controls are read for every frame and the player's aircraft answers in it, the camera with it, at the time the logic has come to rather than a 30th of a second behind ([the player on the clock](architecture.md#the-player-on-the-clock)); the game's clocks move so, and the gun's rounds, the missiles, the debris, the smoke and the explosions ([amounts per step](architecture.md#amounts-per-step)). The other aircraft and the rest of the game still step 30 times a second ([the clock](architecture.md#the-clock)) and are drawn between their steps, as with `framerate=display`, whatever that says. On a display of 30 a second it is the console's game, state for state; faster, the aircraft takes each change of the controls when it is made, not at the next 30th, and flies within a few degrees and a sixth of a second's way of where the console's logic would have it. It starts as the console's until it is done |
| `vertices` | graphics | `native` (the default), `precise`, `console` | how the 3D is drawn. `native` gives the GPU the ground, the buildings, the aircraft, the missiles and the effects (smoke, explosions, exhausts, the gun's rounds, rain, stars) in 3D, as a modern game does ([native 3D](native-3d.md)): the ground's faces are drawn whole at every distance, where the game cuts them finer as they come closer, so its textures no longer shift as the aircraft comes down; a face that reaches behind the camera is clipped there, not dropped; and a far aircraft is drawn with all its faces, where the game leaves out those too small for the console's pixels; and smoke next to the camera is as large as it is, where the console squeezes the whole puff onto the screen. `precise` draws the game's own polygons where the 3D was projected, between the console's pixels, so the scene holds still and its edges are smooth when the window is larger than the console's 320x240 (0.4's drawing). `console` draws them at whole pixels of 320x240, as the console does, with its wobbling polygons |
| `filtering` | graphics | `console` (the default), `smooth` | the textures of the 3D (with `vertices=native`): `console` shows each texel as a square, as the console does; `smooth` blends the four texels about each pixel (bilinear filtering), each looked up in its palette first, and takes none from outside the polygon's own part of the texture, so that what lies beside it in the console's video memory does not show at its edges. The HUD, the text and the menus stay the console's. It starts as the console's because it changes the look: the game's textures are small, and smoothed they are soft |
| `edges` | graphics | `console` (the default), `smooth` | `smooth` draws every polygon's edges anti-aliased (four samples a pixel, where the graphics driver has them); `console` draws each pixel whole. It starts off because of its cost: four times the memory of the picture the port draws into, several hundred megabytes in a window 960 lines high |
| `dither` | graphics | `console` (the default), `off` | `console` draws shaded polygons with the console's dither, a pattern of four by four pixels that hid the steps of its 15-bit colours (a pixel of the window a cell, finer than the console's); `off` draws them plain |
| `far` | graphics | `smooth` (the default), `console` | textures drawn smaller than they are, with `vertices=native`: the far ground, and anything seen along its surface. `smooth`: each pixel is the average of the texels it covers, so far water and far ground are even where the console's glitter; and the ground keeps one picture at every distance, where the game changes to a half-size copy of it two cells from the aircraft (in the mountains of mission 2 the ground's textures shifted there as the aircraft came closer). `console`: the nearest texel, and the game's half-size copies far, as the console draws |
| `depth` | graphics | `on` (the default), `off` | with `vertices=native`, what is drawn in 3D is drawn by its depth: of two things at one place on the screen the nearer shows. The console has no depths, and the game draws far to near by a table of some two thousand places, where a part of an aircraft could show through another (a nozzle through the wing) and a far hillside over a near one. Smoke, explosions and exhausts are drawn after the rest, behind what is before them. `off`: the game's order alone |
| `trace` | | `off` (the default), `on` | `on` keeps a record of the last frames drawn for F9 to write, to find what moves unevenly (below) |

`trace=on` keeps PsyCross's record of the last 600 frames of the flight
drawn (five seconds at 120 a second, some 15 MB), what each polygon was
and where its corners were drawn; F9 writes them to a file
`trace-DATE-TIME.txt` beside `alphaville.cfg`, for `tools/motion.py` to
find what moved unevenly ([releases](release.md)). It is off by default,
and always off on the web.

For example, to keep the console's look:

```
disc=/path/to/Ace Combat 2 (USA).cue
textures=console
vertices=console
widescreen=off
```

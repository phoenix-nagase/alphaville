# Draw distance

`drawdistance=far` and `drawdistance=farther` ([settings](settings.md)) draw the
flight's world two and four times as far out as the console draws it: the
ground, the buildings and the other things that stand on the map, the
aircraft and ground units, the missiles and the effects, with the haze at
the horizon moved back with them. It is a Gameplay setting, off by default
(`drawdistance=console`): targets are seen sooner, which changes the game's
balance ([enhancement kinds](roadmap.md#enhancement-kinds)). It needs
`vertices=native`, the default: what the GPU is given in 3D can be drawn
at any distance, what the console's coprocessor projects cannot (below).

It only draws. The game's logic is the console's with it, state for state
(the `drawdistance` tests): the distances it changes are read by the drawing
alone.

## What holds the console's distance

Measured in the game's code (Bellissima's `src/dat00/flt_main.c`), in the
game's units; a cell of the map is 2048 units across, and the map is 256
cells by 256.

| What | The console's | Where |
|---|---|---|
| The ground's cells and the map's objects | drawn within 34,814 units of the camera, 17 cells: a squared distance of `0x120F7800` in their two-unit steps | `map_draw_rows`, `map_draw_rows_high`, `map_draw_objs` |
| Aircraft, ground units, missiles, smoke and explosions, the gun's rounds, debris | within 17,407 units, half as far: the same number, in units | `obj_draw_all` and what it calls |
| The cells looked at | those of the view's outline on the ground, five points, the far ones 35,838 units out (17,919 two-unit steps: `0x13237401` squared), marked in a grid of 23 rows of 32 cells; widened for the wide view by `MAP_VIEW_*` | `map_find_rows`, `map_find_rows_high` |
| The coprocessor's numbers | an offset from the camera is 16 bits (in two-unit steps for the ground: 65,534 units), a depth 16 bits (65,535 units), a place on the screen 11 | the GTE |
| The order table | `0x880` entries of 16 units: 34,816 units of depth; a face is not drawn from entry `0x880` | display slot 3's, `flt_init` |
| The fog | begins at a depth of 30,720 units (`0x7800`) and ends at 34,816, with the table: 16 copies of each of the ground's palettes, each a step nearer the mission's fog colour; only the ground and the map's objects fade | `flt_init_fog_cluts`, `map_draw_tris` |
| The sky's haze | a band of the fog's colour from the horizon down, as deep as the ground's far edge falls below it from the camera's height (`SKY_FOG_DEPTH`) | `sky_draw` |
| The packet buffers | for each of the two display buffers: 1,536 textured triangles and 1,536 textured quads, 768 and 512 shaded ones, 128 and 128 flat ones | `flt_init_gfx` |
| The game's tables | 64 actors, 16 missiles, 32 sprites, 64 rounds, the mission's debris and map objects | the loops of `obj_draw_all` and `map_draw_objs` |

What follows from them:

- **Nothing of it is in the logic.** The limits are tests in the drawing
  functions; an actor past them flies on undrawn. The setting changes
  those functions' reach and nothing else.
- **The tables hold what exists, not what is seen.** The actors, the
  missiles, the sprites and the debris are the same 64, 16 and 32 whatever
  the distance; drawing further needs none of them larger. The packet
  buffers would have been too small, but with `vertices=native` the
  ground and the models are not in them: each face is a mesh PsyCross
  keeps ([native 3D](native-3d.md)).
- **The coprocessor ends at 65,535 units**, under twice the ground's
  distance, and its offsets a little before. The game's own polygons
  (`vertices=precise`, `console`) therefore stay at the console's
  distance: the setting does nothing with them.
- **Aircraft are drawn half as far as the ground**, and keep that share
  with the setting.
- **The earth's curve is a cone**: the game lowers a cell or a thing by a
  128th of its distance, whatever the distance, so it goes on as it is.

## What the setting does

In the port's versions of the drawing functions
(`src/game/replace/dat00/flt_main.c` and its `flt_main_distance.inc`); the
scale is 2 for `far` and 4 for `farther`.

- **The ground.** The game's outline and its grid are passed by: the
  cells about the camera within the scale's distance (69,628 or 139,256
  units, 34 or 68 cells) are tried one by one, each by a sphere about it
  against the view's four sides and then by its vertices, as the console's
  cells are. The low ground and the high ground's pattern alike.
- **The map's objects**, the same way, all of the mission's rather than
  those in the outline's box.
- **Aircraft, ground units and missiles** the game leaves out for their
  distance are drawn after its own, to 34,814 or 69,628 units, from their
  far models. The smoke, the explosions, the rounds and the debris are
  drawn as far.
- **The order table** goes on in a table of the port's, as many entries
  again for each step of the scale, linked in at the game's last entry.
  With `depthbuffer=on` the meshes are drawn by their depths anyway; with
  `depthbuffer=off` this keeps the game's order, far to near, past the console's
  distance too.
- **The fog** ends at the ground's new far edge, 69,632 or 139,264 units.
  It begins where its band stays as tall on the screen as the console's:
  at 54,972 and at 90,824 units, the last fifth and the last third of the
  way, where the console's is the last eighth. By the same share of the way
  the band would be a half and a quarter as tall, a hard edge on the
  horizon. With `pixellighting=off` the 16 palette copies are spread over
  the same depths.
- **The sky's haze** is left as it is: the ground's far edge is nearer the
  horizon than the console's, so the band lies under the ground.
- **The meshes' depths** in PsyCross are the logarithm of 1 to 262,144
  units (they were 1 to 65,536), still under a millionth of the depth a
  step of the buffer.

Within the console's distances everything is given as without the
setting, a mesh a face. Past them a cell or a map object is one mesh of
all its faces, at the order table's entry of the farthest: there are four
or sixteen times as many cells, and a packet a face would be as many
times the packets.

A change takes effect at once, at the next scene drawn.

## What it draws and costs

The `drawdistance` tests' flights (20 seconds each, shooting), a frame's
median:

| Mission | Setting | Cells past the console's distance | their faces | Meshes a frame (without) |
|---|---|---|---|---|
| 1, an interception over the sea and its islands | `farther` | 1,893 | 2,782 | 2,321 (257) |
| 1, with `pixellighting=off` and `depthbuffer=off` | `far` | 403 | 578 | 820 (255) |
| 8, the attack on a mine in the hills | `farther` | 1,893 | 10,098 | 2,406 (691) |
| 16, the canyon | `far` | 52 | 504 | 386 (338) |

Over mission 1's flight 4,922 map objects and 4,043 models (aircraft,
ground units and missiles) were drawn past the console's distances, over mission
8's 3,839 and 1,956. No mesh was left out for want of a packet.

A frame's time by `tools/frametime.py --scenes canyon,sea --sizes
1280x960,2560x1440 --settings default,drawdistance=far,drawdistance=farther`:
mission 16's canyon, and mission 1's start high over the open sea, which
has the most ground in view. The medians in milliseconds on an Apple M1
([what a frame costs](native-3d.md#frame-cost) has the other settings):

| scene | window | `console`: frame | cpu | gpu | `far`: frame | cpu | gpu | `farther`: frame | cpu | gpu |
|---|---|---|---|---|---|---|---|---|---|---|
| canyon | 1280x960 | 9.62 | 3.07 | 8.35 | 10.86 | 3.07 | 9.30 | 12.00 | 3.88 | 9.81 |
| canyon | 2560x1440 | 13.69 | 3.64 | 12.26 | 15.32 | 4.01 | 13.63 | 16.69 | 4.00 | 14.59 |
| sea | 1280x960 | 6.65 | 2.55 | 5.50 | 8.80 | 3.05 | 7.34 | 13.35 | 4.42 | 10.59 |
| sea | 2560x1440 | 11.47 | 3.31 | 10.22 | 12.62 | 3.55 | 11.13 | 16.63 | 4.86 | 13.45 |

`far` costs one to two milliseconds of the GPU's; `farther` one and a half
to five, most over the open sea, where the most ground is in view. The
CPU's part is up to half a millisecond with `far` and up to two with
`farther`: trying 20 thousand cells by their spheres and giving two
thousand of them. At 60 frames a second a frame has 16.7 ms: at 2560x1440
`farther` is at that on this GPU with the other defaults
(`msaa=off` gives some milliseconds back, [settings](settings.md)).

Up at the game's ceiling, where the ground is the high pattern, the
`distance-high` test's flight has 28 thousand of its cells past the
console's distance.

What a frame gives the GL, by `--log cost`, the medians of a frame (the
most) over the flight's last ten seconds, 1280x960: mission 4's attack on
the harbour, the most draw calls of the campaign's flights, and mission 7,
the most vertices with `farther`:

| Mission | Setting | Draw calls | Vertices | State changes | Uniforms |
|---|---|---|---|---|---|
| 4 | `console` | 44 (72) | 4,779 (5,289) | 48 (66) | 377 (676) |
| 4 | `far` | 72 (93) | 10,576 (11,268) | 48 (66) | 676 (854) |
| 4 | `farther` | 76 (103) | 29,023 (29,868) | 48 (66) | 718 (959) |
| 7 | `console` | 32 (39) | 3,837 (3,984) | 41 (46) | 261 (327) |
| 7 | `far` | 35 (40) | 11,454 (11,757) | 41 (49) | 285 (335) |
| 7 | `farther` | 43 (54) | 37,551 (38,004) | 41 (49) | 369 (482) |

Three tables a frame, three uploads of vertices; no upload of VRAM's whole
texture and no picture read back from the GPU. The far ground adds
vertices, not draw calls: its faces go into the runs of the order table
the near ground's are in. With the CPU no longer waiting for the GPU each
frame ([native 3D](native-3d.md#the-cpu-waiting-for-the-gpu)), a frame's
time is the GPU's: on the M1 at 1280x960, with little else running,
mission 1's open sea took 3.1 ms a frame with the console's distance,
4.8 with `far` and 8.3 with `farther` (some 320, 210 and 120 frames a
second), and 3.5 with `farther` and `mipmapping=off`. What `farther` cost was
the far ground's averaged textures, up to 64 texels a pixel over the
wider ring of ground, below.

### The meshes' mipmapped copies

With `mipmapping=on` a pixel of the far ground is the mean of the texels it
covers ([settings](settings.md)). PsyCross first took that mean at every
pixel: up to 64 texels, each looked up in VRAM, then in its palette, then
in the table of colours, one after the other. Looking level at the
horizon, a wide window has the most far ground in view, each pixel of it
covering the most texels, and many thin far faces whose pixels the GPU
shades in blocks of four whatever they cover: the cost grew with the
distance and with the window's width. A playtest at 240 frames a second in
a wide window on a fast GPU had 240 with the console's distance, 76 with
`far` and 20 with `farther`.

Now a face's part of the texture (any size, up to the page's 256 texels;
the ground's tiles are 32 and 64) is copied once, through its palette,
into a layer of an array texture of 64 by 64 (a larger part averaged down
to it), with its mipmaps. A part a texel short of a power of two, as a
quarter of the ground's faces are (63 or 31 of a tile's 64 or 32 texels),
is copied with the texel past it: then each level's texel is whole texels
of the console's, where a copy of 63 stretched to 64 had texels of two
mixed in its smaller levels, and with `bilinear=off` the ground changed
from the console's texels to those, a line following the aircraft where a
pixel covers a texel. Each level's texel is the mean of four of the
level before, and the GPU samples those (a few lookups a pixel at any distance):
with `bilinear=on` trilinear and anisotropic; with `off` each level's
nearest texel, the two levels about the pixel's size blended, so a texel
stays square as the console's are, with no line across the ground where
one level gives way to the next. Each texel keeps the share of its texels the
console draws as its alpha, so undrawn texels still have no part in the
colour. A copy is made on the CPU from its copy of VRAM and uploaded (some
0.03 ms), when a face first needs it and again when the words it was made
from change: the sea's palette, changed at every step of the game's, makes
18 copies a step in mission 1 (none in the frames between); the first
frame of a flight with `farther` some 800. 1,024 copies are kept, 22 MB a
texture in `GL_RGBA8`, the one format every driver (OpenGL 3.3, OpenGL ES
3.0, WebGL 2) stores and filters alike, cleared when the texture is made,
and one drawn in the last 16 frames is not given to another.

The copies are never uploaded into a texture the GPU may still be drawing
from. There are three textures of them, and the frames are drawn from one
at a time. The copies made are kept on the CPU (22 MB) and uploaded into
the next texture the GPU is done with, which a fence after the last
frame drawn from each says (OpenGL 3.2's and ES 3.0's). That texture is
given every copy made since it was last drawn from, and the frames then
go on drawing from it; where all three are still drawn from, the game
waits for the one drawn from longest ago. A GL keeps writes into a texture
in use apart from the frames still to be drawn from it itself, but an
Adreno 740's driver (Android, OpenGL ES 3.2 V@0676.53) lost some, the
first level of a copy, with no error: that copy's undrawn texels, none of
the sea's colour, left squares of the background's colour in the far sea.
`PsyX_Mesh_FarCheck` reads every copy back from the GPU and compares it
with what was uploaded, which a development build does at the end of a
flight (the log's `read back from the GPU` line): uploaded into the one
texture drawn from, 690 of 764 copies were lost so on that GPU; through
the ring, none of some 2,400 in each of four flights, nor on a Mac's OpenGL and
OpenGL ES. `mesh-gpu` does the same without the disc: copies made anew at
each of 120 frames, read back after (an upload left out on purpose fails
it). A
face that finds none free is drawn with the nearest texel (none in the
tests' flights). `--log cost` counts the copies made a frame
(`farcopies`), and `frame-cost` and `frame-cost-horizon` keep them within
bounds ([testing](testing.md)).

Where a pixel covers a texel or less the face is the console's own texel,
read from VRAM word by word as the console's GPU reads it (`texelFetch`),
not the copy's first level, which stretches a part smaller than 64 texels.
Which one a pixel is, and the copy's level, come from how far the place in
the texture moves from one pixel to the next (the derivatives), which the
fragment shader takes first, before the fog's end discards anything: once a
pixel of the GPU's block of four is discarded, OpenGL ES leaves the others'
derivatives undefined, and a phone's driver may then pick any level (the
far ground warped, or static, along the fog's end). `shader-order` checks
that ([testing](testing.md)).

The look is the same as the averaging's before them: the `texels-far` and
`drawdistance` tests pass unchanged; in `far-picture` the river's glints
are 0.04 to 0.20% of the pixels (0.72 to 0.91% with the nearest texel); a
checker of single texels drawn a third of a texel nearer changes by 22 of
255 a pixel, where the nearest texel changes by 103 (`mesh-gpu`). OpenGL ES
(through ANGLE) gives the same numbers. Without the 64-texel average for parts larger
than a copy, the `frame-cost-horizon` flight's GPU time on an M1 at 2560x1080
fell from 5.3 to 4.75 ms a frame with `farther`, and from 4.0 to 3.75 with
the console's distance.

`tools/frametime.py --scenes sea,hills --sizes 2560x1080,3440x1440
--settings default,drawdistance=far,drawdistance=farther`: mission 1's start over
the sea and mission 8's over hills, level toward the horizon. The GPU's
median in milliseconds on the M1, before and after, each run beside the
other, the lower of two. Other work was drawing on the same GPU, so every
time is several times what it is on its own and good to some ten
milliseconds; what counts is the rows' shape:

| scene | window | `console`: before | after | `far`: before | after | `farther`: before | after |
|---|---|---|---|---|---|---|---|
| sea | 2560x1080 | 47.0 | 42.4 | 52.6 | 46.6 | 63.0 | 43.0 |
| sea | 3440x1440 | 52.3 | 58.4 | 85.2 | 55.4 | 79.5 | 58.7 |
| hills | 2560x1080 | 39.7 | 29.7 | 60.1 | 56.6 | 94.2 | 30.1 |
| hills | 3440x1440 | 60.1 | 71.7 | 97.6 | 80.6 | 145.5 | 52.5 |

Before, `farther` took the GPU 1.3 to 2.4 times the console's distance,
most in the wider window and over the hills; after, it is within the
times' noise of the console's distance at both sizes. With less other
work on the GPU, mission 1's sea at 2560x1080 took 23 to 25 ms a frame
with the console's distance, 43 to 46 with `far` and 65 to 66 with
`farther` before, and 21 to 27, 25 to 27 and 28 to 36 after.

## Not done

- With the game's own polygons (`vertices=precise`, `console`) the
  distance is the console's.
- The far models are the game's own; an aircraft past the console's
  distance has the few faces its far model has.
- A far cell's faces are in one mesh at one place in the game's order,
  so with `depthbuffer=off` two far cells' faces are not sorted among each
  other.

## Tests

`distance-1`, `-16`, `-8`, `-palettes`, `-high`, `motion-distance` and
the `settings` test's switches ([testing](testing.md)).

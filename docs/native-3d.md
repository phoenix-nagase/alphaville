# Native 3D (0.5)

The plan for drawing the world's meshes as a modern game does, rather than
as the console's GPU does. [Roadmap](roadmap.md).

## Why

The console has no 3D on its GPU. The game turns each vertex into a whole
pixel of 320 by 240 with the geometry coprocessor and hands the GPU flat
polygons; the GPU fills them, its textures laid across the screen. Since
0.2 the port reconstructs the 3D around that: PsyCross keeps where each
vertex fell between pixels and its depth, finds them again by the whole
pixel the game wrote, and draws the polygon there with its texture in
perspective ([architecture](architecture.md#resolution)). It holds the
scene still, but it guesses: a corner is matched by its pixel, so where
two things meet at one pixel it can take the wrong one (0.4's sky and
buildings, [refresh rate](refresh-rate.md)), and a corner the game placed
itself is not found at all.

What is left is the game's own work around the console's limits:

- **The ground is cut finer as it comes closer.** `map_subdiv_quad` and
  `map_subdiv_tri` split a cell into four, then sixteen, at set distances,
  so that the console's flat textures bend less and big polygons near the
  camera stay inside the coprocessor's range. Each cut's texture
  coordinates are the corners' halved and rounded down, so at each
  distance where a cell is cut again its texture moves by up to a texel,
  more at the deeper cuts: the ground's textures "readjust" as the
  aircraft comes closer.
- **Polygons near the camera are dropped or cut** by the game, as the
  console cannot clip; a polygon partly behind the camera is gone.
- **Order, not depth:** everything is drawn far to near by the game's
  ordering tables, so what overlaps at the same depth sorts by the
  table's slots.

## The approach

The game's drawing functions for the world are replaced (as the port
already replaces them, [architecture](architecture.md)) to hand PsyCross
**meshes**: each object's triangles and quads with their vertices in the
camera's space, in floating point, and their texture coordinates, texture
page, palette, colours and blending as the game gives them. PsyCross draws
them with a projection matrix made from the coprocessor's (its screen
distance and centre, and the wide view's), so the GPU clips them at the
camera and at the screen and interpolates the textures in perspective. No
vertex is rounded to a pixel and no corner is looked up.

**The order stays the game's.** A mesh is linked into the game's ordering
table where its polygons would have gone, as a packet of PsyCross's own
(the console's GPU never sees it). PsyCross already turns the table into
one stream of vertices in order; a mesh adds its triangles to the stream
at its place. The sky, the HUD, the text and the effects drawn flat stay
as they are and sort with the meshes as before. A depth buffer, for what
the game sorts wrongly, is a setting to try afterwards, not the start.

**The game's cuts go.** With the textures in perspective and the GPU
clipping, a cell is drawn whole at every distance; what the game cut a
polygon for no longer applies.

**The places are the precise ones** the port already works out for the
sub-pixel table: the camera's place and angles with their fractions, each
cell's translation without its rounding and each vertex bent by the
earth's curve at its own place, the frames between placed from the poses
([refresh rate](refresh-rate.md)).

## The order of the work

1. **Measure.** The motion trace gains each corner's texture coordinates,
   and `tools/motion.py` the texture's moves on a polygon from frame to
   frame (for the ground's cuts: the texel at a place on the ground, as
   the aircraft comes closer). A test flies low toward the ground and
   checks it. This is the measure the native path has to bring to zero.
2. **Meshes in PsyCross**, generic: the packet, the vertex format with
   camera-space positions, the projection, clipping, the trace's records
   for them, and a test of its own (a mesh drawn the same as the same
   polygons projected, where both can be drawn).
3. **The ground**: the cells (`map_draw_rows`, `map_draw_tris` and the
   high map's) as meshes, uncut. The measure above at zero. *Done*
   ([below](#the-ground-done)).
4. **The buildings** and the map's other objects. *Drawn as meshes with
   the ground*, their models being of the cells' kind; their measure (the
   textures' moves on them, near a city) is still to be made.
5. **The models**: the aircraft, the missiles, the ground targets
   (`mdl_draw_gt`, `mdl_draw_ft`) and the aircraft behind the camera, lit
   by the sun (`mdl_draw_lit`: its colours still the coprocessor's
   lighting, its places the port's).
6. **What is left projected**: the effects, the shadows, the target
   boxes, each either a mesh or kept as it is, case by case.
7. **The setting**: `vertices=native` the default; `precise` keeps 0.4's
   reconstruction, `console` the console's whole pixels.

Then what the meshes make possible ([roadmap](roadmap.md#05-native-3d)):
a depth buffer to try, shading per pixel (the cuts made the game's
per-vertex shading finer; uncut, it would be coarser), smooth edges,
texture filtering with smaller copies for the far ground, the HUD's lines
at the window's resolution, and dithering as a setting.

Also in 0.5, from the [refresh rate](refresh-rate.md)'s plan: the demo and
the replays drawn between their recorded poses.

## The ground, done

`vertices=native`, the default ([settings](settings.md)); how it is drawn
is in the [architecture](architecture.md#resolution). What it showed:

- **The measure is at zero.** In the test's low flight over mission 1's
  sea, 858 of the 580 thousand places followed in the ground's textures
  jumped with the game's polygons, by up to 2.36 pixels; as meshes none of
  a million does. In mission 12's hills, flown the same way, the game's
  polygons jump by up to 11.5 pixels; as meshes, none. Over the high
  ground's pattern, which 0.4 did not place between pixels at all, by up
  to 18 before; none now.
- **The cuts did more than cut.** The game's cut of a quad puts its
  middle half-way between corners 0 and 3, so a quad cut again and again
  is the triangles 0 1 3 and 0 3 2, the other diagonal than the GPU's. A
  quad that is not flat, or whose texture does not lie evenly, is so
  another shape, with another lie of its texture, near than far, and the
  game's ground changes where the cuts begin: that, more than the
  rounding of the texture places, is the largest of the jumps. Uncut, a
  quad has to be one or the other at every distance; it is the near one,
  which is what a player sees large, for the quads the game cuts, and the
  GPU's for those it never does. Far, such a quad therefore differs from
  the console's by its fold, less than a pixel for nearly all.
- **A depth buffer was already there.** PsyCross's render target has one,
  and its GL tested it; the console's polygons all have one depth, so it
  never showed until meshes, which have their own, failed it wherever a
  polygon had been drawn (the far ground over the sky's haze was missing).
  Meshes are now drawn in the table's order alone, like everything else;
  a depth buffer for them is still the setting to try afterwards. It was
  found by looking at a picture: the traces had every polygon in its
  place. The `ground-picture` test now compares the pictures drawn both
  ways, and `mesh-gpu` draws a mesh over a polygon.
- **The view's edges.** The game leaves out a cell or a face whose
  vertices all land past one edge of the screen; for vertices behind the
  camera, which the coprocessor cannot project, that test is wrong either
  way, and low over the ground the cell under the aircraft could go. The
  meshes are tested against the view's planes in 3D and clipped by the
  GPU. The same goes for the facing test: by the face's plane and the
  camera's place, it holds for a face that reaches behind the camera,
  which the game kept, cut and tested piece by piece.
- **The motion trace** needed a polygon's corners behind the camera: they
  are written with their depths, negative, and `tools/motion.py` places a
  texture's texels on such a polygon from them.
- **Less work.** Giving the ground and the buildings as meshes takes a
  twentieth of a millisecond a frame in the test's low flight, where
  projecting and cutting them took 0.7 ms, and 0.1 ms over the demo's
  city, where it took 2.2; PsyCross parses the frame's tables in under
  half the time, with no vertices to find again
  ([architecture](architecture.md#resolution)).
- **Not done with it**: the camera's rotation is still the game's, in
  4096ths (the frames between round the turned matrix to it too); the
  per-vertex shading that the cuts made finer is the fog's alone on the
  ground, a palette a face, as before.

## Tests

- The textures' moves (above) at zero for the ground (`texels`,
  `texels-high`), then the buildings and the models, in the flights the
  tests fly; and the pictures drawn both ways alike (`ground-picture`).
- The `motion` test's bends, borrowed corners and flips, for meshes as for
  polygons.
- The look, widescreen at every shape, tall windows and `hud=edges`, as
  now.
- The game plays the same: the state logs of every mission and the
  campaign are unchanged, since only drawing changes.

## Generic

The meshes are PsyCross's, for any game on it; the motion trace and
`tools/motion.py` already are. What the game's functions hand PsyCross is
Alphaville's, and Bellissima's comments carry what is learned about the
game's data (the cells' and models' formats, the cuts) as it is found.

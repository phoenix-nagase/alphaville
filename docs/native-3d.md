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
   high map's) as meshes, uncut. The measure above at zero.
4. **The buildings** and the map's other objects.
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

## Tests

- The textures' moves (above) at zero for the ground, the buildings and
  the models, in the flights the tests fly.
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

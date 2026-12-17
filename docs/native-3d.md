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
4. **The buildings** and the map's other objects. *Done*, drawn as meshes
   with the ground, their models being of the cells' kind; their measure
   is [below](#the-models-done).
5. **The models**: the aircraft, the missiles, the ground targets
   (`mdl_draw_gt`, `mdl_draw_ft`) and the aircraft behind the camera, lit
   by the sun (`mdl_draw_lit`: its colours still the coprocessor's
   lighting, its places the port's). *Done* ([below](#the-models-done)).
6. **The effects**: the gun's rounds, the smoke, the explosions, the
   shadow, the exhausts, the rain, the stars and the debris as meshes,
   PsyCross's meshes taking lines and points for them; the HUD's target
   boxes placed between pixels. *Done* ([below](#the-effects-done)).
7. **The setting**: `vertices=native` the default; `precise` keeps 0.4's
   reconstruction, `console` the console's whole pixels.
8. **The camera in floating point**: the meshes' view made of what the
   game makes its camera of, not of the game's matrix. *Done*
   ([below](#the-camera-done)).

Then what the meshes make possible ([roadmap](roadmap.md#05-native-3d-released-2026-12-11)),
done as [settings](settings.md): shading per pixel (`pixellighting=on`, the
default, [below](#shading-per-pixel-done)), far textures mipmapped (`mipmapping=on`) and the
meshes drawn by their depths (`depthbuffer=on`), both the default
([below](#far-textures-and-depths-done)), texture filtering
(`bilinear=on`), smooth edges (`msaa=on`, the default since the
render target is the window's, [below](#the-picture-finished)), the
dither's pattern left out (`dithering=off`), the HUD's lines at the
window's resolution (`thinlines=on`, the default) and the 2D's texels even
at every window size (`sharpbilinear=on`, the default).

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
- **Not done with it** then: the shading that the cuts made finer is the
  fog's alone on the ground, a palette a face; it is [per
  pixel](#shading-per-pixel-done) since. (The camera's rotation, the
  game's in 4096ths then, is [in floating point](#the-camera-done)
  since.)

## The models, done

With `vertices=native` every model `obj_draw_all` draws is meshes: the
missiles and the actors (the far and middle models, a colour a face; the
near ones, a colour a corner) and the parts of the player's aircraft seen
from behind, lit; how is in the [architecture](architecture.md#resolution).
What it showed:

- **The same polygons at the same places.** In a flight that looks about
  from behind the aircraft, a mesh's corner is within the trace's
  hundredth of a pixel of where the coprocessor projected the same vertex,
  for the other aircraft and for the player's with the view at rest, and
  the pictures drawn both ways differ in fewer than two pixels in ten
  thousand (the `models-mesh` and `models-picture` tests). The colours are the game's:
  the lit model's are still worked out by the coprocessor's light, corner
  by corner.
- **A far aircraft is whole.** The game leaves out a face whose first
  three corners do not run clockwise on the screen, by their whole pixels:
  that also drops every face whose three pixels fall in a line, as most
  faces of a model a few pixels across do. In that flight the game draws
  2200 polygons of the other aircraft where the meshes are 8700: at four
  times the console's resolution a far aircraft was a few scattered
  triangles, another few each frame. The facing is now tested in 3D, as
  the ground's, and every face that faces the camera is drawn. Of the
  player's aircraft seen from behind, one face in ten was so left out.
- **No vertex is looked up.** Seen from behind, the aircraft's parts and
  body have vertices that fall on the same whole pixel, and one corner in
  eleven of its polygons was drawn at another of its vertices: for most
  the same place, where parts meet; for one corner in a hundred a pixel
  and more away, up to nine. A model beside the camera has corners past the
  coprocessor's range of pixels, which it clamps, and behind the camera,
  which it cannot project: such polygons were drawn wrongly or not at all;
  the meshes are clipped by the GPU.
- **The roundings that were left.** A part of the aircraft that moves with
  the controls is placed by the game to a quarter unit, three quarters of
  a pixel at the aircraft's distance; and the port's turn of the aircraft
  into the look's view went through the coprocessor's matrices, rounded
  the same way: turned, the aircraft was up to a pixel and a third from
  where it belongs, by a different fraction each frame. Both are worked
  out in floating point now (the exhausts, still projected, are given the
  same translation).
- **The motion is as it was**: in the replay's close views nine in ten of
  the aircraft's corners bend by 0.06 of a pixel at the frames between and
  0.09 at the updates', as before (the `motion-replay` test), with no
  corner at a whole pixel. What bent them was the camera's rotation, the
  game's in 4096ths: 0.01 at both [since](#the-camera-done).
- **The buildings' measure.** In the title's demo, whose recording flies
  low through a city, none of 42 thousand places followed in the
  buildings' textures jumps, between two cuts of its camera; with
  `vertices=precise` 700 of 35 thousand do, by up to 30 pixels: a
  building's faces are cut as the ground's are, and their pieces' corners
  are found again among many at the same pixels (the `texels-buildings`
  tests). The missions start far from their cities (the demo's is 120
  thousand units from its mission's start, more than a minute's flight),
  so the test flies the demo, not a script.
- **Less work**, again: what flies takes 0.02 ms a frame to give as
  meshes, where projecting it takes 0.035 to 0.05 (an Apple M1; the
  flights of the tests).

The menus' model viewer (the game's MODEL DISPLAY, which the
[Extras](extras.md) open) draws its model as meshes too, the same way
(`mmdl_draw_gt`, brief_main.c): one model large, turned at leisure, where the
roundings show most. The A-4 seen from the side is 123 faces.

## The effects, done

With `vertices=native` nothing of the flight's scene is projected by the
coprocessor any more: the gun's rounds, the smoke, the explosions, the
player's shadow, the exhausts, the rain, the stars and the debris are
meshes too; how is in the [architecture](architecture.md#resolution).
What it showed:

- **A sprite was a quad in 3D all along.** The smoke and the explosions
  are not the GPU's sprites, sized by a depth: the game turns four corners
  about the puff's place to face the screen (the camera's roll undone, so
  a puff stays upright to the horizon) and projects them. The shadow is
  the same quad laid flat on the world, turned with the aircraft. As
  meshes they are those four corners, placed without the rounding.
- **Lines and points.** The rounds and the rain are the console's lines
  between two projected points, the stars and the debris' sparks its
  one-pixel tiles at one. PsyCross's meshes take both now
  (`PsyX_Mesh_Line`, `PsyX_Mesh_Point`): placed in 3D with the polygons,
  cut at the near plane, and drawn flat, a pixel of the console's wide at
  every depth as before, at the window's resolution.
- **Whole units.** The game places each of these by its offset from the
  camera in whole units (quarter units within 1000), then rounds the
  turned offset again: half a pixel 400 units away, a different fraction
  each frame. In a combat flight, of the rounds and the puffs that move
  less than four pixels in two frames, nine in ten are within 0.08 of a
  pixel of the line through the frames before and after as meshes, and
  within 0.5 as the game's packets (the `motion-effects` test); the
  median is 0.01 against 0.13.
- **The pictures are the same**, to 0.1% of a frame's pixels, in the rain,
  under the stars, with the debris of targets blown up and the exhausts
  from behind the aircraft (the `effects-picture` tests), but for one
  case: **smoke around the camera.** A missile's first puffs of smoke are
  a few units from the camera. Their corners project thousands of pixels
  off the screen, where the coprocessor's pixels end at 1023 either way:
  the game's quad is the whole puff squeezed into those, bright across
  the view for a few frames. The mesh is as large as the puff is, a haze
  the view is inside of. Half a second after a launch a fifth of the
  picture differs so.
- **The target boxes follow their targets.** A box is a mark of the HUD at
  the whole pixel its target lands on, and the game turns the target's
  offset for it by a matrix made from the camera's whole angles, a step of
  which is 0.6 of a pixel: the box stepped about an aircraft that glides.
  Each box, with its icon, label and range, is now drawn the part of a
  pixel further that the same projection gives with the camera's own
  matrix and no rounding (`PsyX_Nudge_Add`); nine frames in ten it is
  within 0.04 of a pixel of the line through the frames before and after
  (0.07 with the view turned), where its whole pixel is half a pixel off
  (the `hfr` tests). The game's list of boxes, and what it reads of it,
  are as they were.
- **Between the updates** the smoke, the explosions, the shadow and the
  debris are now placed as the rounds are ([refresh rate](refresh-rate.md)):
  the shadow no longer runs an update ahead of the aircraft.
- **Less work**, here too: the rounds and the smoke of the combat flight
  take 0.005 ms a frame to give as meshes, where projecting them takes
  0.04 (an Apple M1).
- **Kept as they are**: the gun's flash in the cockpit, a quad the game
  places on the screen itself; the gun's lead point and the missile's
  seeker, marks of the HUD at whole pixels (the seeker moves on its own).
  The rain's streaks and the stars are given relative to the camera by the
  game's update, 30 times a second.

## The camera, done

With `vertices=native` the meshes are seen by a camera whose rotation is
kept in floating point, beside the game's; how is in the
[architecture](architecture.md#resolution). What it showed:

- **A step of an angle is 0.6 of a pixel.** The game makes its camera's
  matrix from three whole angles, 4096 to a turn, with sines to 14 bits,
  and cuts it to 12: everything on the screen moved by up to a third of a
  pixel with the angles' rounding and a tenth with the matrix's, a
  different fraction each update. The frames between placed the camera's
  matrix between two such and rounded it to 12 bits again.
- **Behind the angles there is more.** The game's cameras are made of
  three things, and the port takes each camera's rotation from the one it
  was made of, told by its giving the game's matrix within the roundings:
  - *the player's attitude*, in the cockpit and behind the aircraft. With
    the expert controls the game keeps the attitude as a matrix to 14
    bits, turned a step at a time, takes whole angles from it, and makes
    the camera of those; the camera is the attitude itself now. With the
    other controls the attitude is the whole angles, and the camera is
    made of them in floating point;
  - *the direction to something*: the kill camera, the replays' and the
    sequences' cameras look from a place at the player, a target or a
    point they circle, their angles that direction's, rounded. The camera
    looks along the direction between the two places;
  - *whole angles*, for any other.
  The look's free turn of the camera is that turn of the rotation; its
  view of the target, made in the game's whole numbers, is the matrix it
  made.
- **Between the updates** the rotation is placed between the two updates'
  and not rounded.
- **The measure.** In the `motion` test's flight (rolling and climbing,
  four frames drawn for each of the game's), nine in ten of the ground's
  corners bend from the line through the frames before and after by 0.005
  of a pixel at the frames between (the trace's step), where they bent by
  0.065; the buildings' by 0.02 (0.06), the other aircraft's by 0.005
  (0.07). With the expert controls 0.015, 0.025 and 0.025, where the
  game's camera gives 0.065, 0.07 and 0.07. In the replay's close views
  the aircraft's corners bend by 0.005 between and 0.01 at the updates
  (0.06 and 0.09), the ground's 0.005 between (0.07); the gun's rounds
  and the smoke of the combat flight 0.02 (0.065). No corner borrowed, at
  a whole pixel or flipped, as before (the `motion`, `motion-effects`,
  `motion-replay` and `camera` tests).
- **What is left at the updates is the flight's own.** At the game's
  frames the ground still bends by 0.085 in that flight (0.105 before),
  0.12 with the expert controls (0.155): the aircraft turns by whole
  steps of an angle each update, one more or fewer from an update to the
  next, which is a change of 0.6 of a pixel in what the view moves by;
  the frames between follow it faithfully. That is the logic's, for
  [0.6](roadmap.md#06-delta-time)'s finer state.
- **The aircraft seen from behind is carried by the camera.** The game
  does not place the player's aircraft in that view from where it is: it
  draws it at a set offset in the camera's space, and puts the camera
  that offset behind the aircraft, turned by the whole angles' matrix and
  rounded to half a unit. With the camera's rotation the attitude itself,
  its place is the offset turned by that (the world is drawn from there),
  and the aircraft stays where the game draws it. With the look turning
  the view, the aircraft is turned about its place by what is between the
  two rotations, in floating point: nine in ten of its corners bend by
  0.005 of a pixel between the game's frames and 0.075 at them, where the
  turn through the game's matrices, each cut to 12 bits and the place to a
  quarter unit, gave 0.43 and 0.6.
- **The sky and the target boxes follow.** The sky is drawn flat from the
  camera's angles: it is given the fractions the rotation has over the
  whole angles. A target box is placed by the same rotation as the mesh
  under it: nine frames in ten within 0.01 of a pixel of the line through
  the frames before and after (0.07 before; the `hfr` tests).
- **The game's camera is untouched**: its angles, its matrices, and all
  the game reads of them. Each mesh's vertex is worked out with the game's
  matrix, as before, and then turned by what is between that matrix and
  the rotation; the state logs are the same.

## The picture, finished

### Frame cost

`tools/frametime.py` times the frames of two heavy scenes, the title's
demo low over its city (seven seconds, 211 frames) and mission 16's river
canyon (five seconds, 151 frames), with each graphics setting changed on
its own, at 1280x960 and at 2560x1920 ([`--frame-times`](release.md#what-a-frame-costs---frame-times)).
The medians, in milliseconds, on an Apple M1 (its GL 4.1 on Metal), the
game running on its own time (`--fast`); "frame" is the host's time for a
frame, the CPU's and the GPU's work overlapping. Before: the render target
all of VRAM at a whole scale; after: the window's size. Both builds had
`msaa=off` then, so "default" is without smooth edges and the
`msaa=on` row is what the new default costs.

| scene | window | setting | before: frame | cpu | gpu | after: frame | cpu | gpu |
|---|---|---|---|---|---|---|---|---|
| city | 1280x960 | default | 4.85 | 1.45 | 4.00 | 3.24 | 1.25 | 2.36 |
| city | 1280x960 | `vertices=precise` | | | | 2.08 | 1.34 | 1.36 |
| city | 1280x960 | `bilinear=on` | | | | 3.22 | 1.23 | 2.35 |
| city | 1280x960 | `msaa=on` | 16.65 | 2.34 | 15.60 | 4.56 | 1.29 | 3.68 |
| city | 1280x960 | `mipmapping=off` | | | | 1.83 | 0.78 | 1.18 |
| city | 1280x960 | `depthbuffer=off` | | | | 3.09 | 1.16 | 2.30 |
| city | 2560x1920 | default | 16.36 | 3.63 | 14.79 | 5.69 | 1.21 | 4.78 |
| city | 2560x1920 | `vertices=precise` | | | | 4.45 | 2.06 | 3.45 |
| city | 2560x1920 | `bilinear=on` | | | | 6.11 | 1.84 | 4.99 |
| city | 2560x1920 | `msaa=on` | 73.56 | 2.23 | 72.63 | 12.70 | 3.28 | 11.37 |
| city | 2560x1920 | `mipmapping=off` | | | | 4.66 | 1.48 | 3.73 |
| city | 2560x1920 | `depthbuffer=off` | | | | 5.71 | 1.81 | 4.56 |
| canyon | 1280x960 | default | 7.16 | 1.84 | 6.16 | 5.85 | 2.28 | 4.78 |
| canyon | 1280x960 | `vertices=precise` | | | | 4.30 | 2.23 | 3.04 |
| canyon | 1280x960 | `bilinear=on` | | | | 5.43 | 2.13 | 4.45 |
| canyon | 1280x960 | `msaa=on` | 16.85 | 2.16 | 15.86 | 9.77 | 3.60 | 8.41 |
| canyon | 1280x960 | `mipmapping=off` | | | | 3.94 | 1.85 | 3.04 |
| canyon | 1280x960 | `depthbuffer=off` | | | | 5.79 | 2.25 | 4.81 |
| canyon | 2560x1920 | default | 20.00 | 4.00 | 18.34 | 11.19 | 3.76 | 9.69 |
| canyon | 2560x1920 | `vertices=precise` | | | | 8.05 | 3.08 | 6.13 |
| canyon | 2560x1920 | `bilinear=on` | | | | 10.43 | 2.75 | 9.25 |
| canyon | 2560x1920 | `msaa=on` | 76.45 | 3.96 | 74.99 | 16.74 | 4.39 | 15.14 |
| canyon | 2560x1920 | `mipmapping=off` | | | | 9.04 | 3.41 | 7.67 |
| canyon | 2560x1920 | `depthbuffer=off` | | | | 10.48 | 3.09 | 9.23 |

Shading per pixel, measured later with the defaults of then (smooth edges
on, so these are not the table's "default" rows), two or three runs of
each, the medians' range:

| scene | window | `pixellighting=on` (the default): frame | gpu | `pixellighting=off`: frame | gpu |
|---|---|---|---|---|---|
| city | 1280x960 | 4.71 to 4.82 | 3.84 to 3.94 | 4.73 to 4.95 | 3.85 to 4.03 |
| city | 2560x1920 | 13.09 to 13.22 | 11.61 to 11.73 | 13.13 to 13.26 | 11.67 to 11.70 |
| canyon | 1280x960 | 10.47 to 10.68 | 8.98 to 9.16 | 10.28 to 10.49 | 8.88 to 9.00 |
| canyon | 2560x1920 | 16.20 to 17.24 | 15.54 to 15.60 | 16.13 to 16.70 | 15.41 to 15.46 |

Other work ran on the computer at the same time, so a time is good to a
few tenths of a millisecond, and a row within that of the default's
(filtering, depths) costs nothing to speak of. What it shows:

- **The frame is the GPU's.** The CPU's part is one to four
  milliseconds in every row; the GPU's is the rest.
- **The old target cost most of it.** Drawn to all of VRAM at a whole
  scale, five times the window's pixels at 1280x960 and 44 million at
  2560x1920, a frame cost the GPU twice to three times what it does at
  the window's size, and with four samples a pixel four to five times as
  much again: 73 ms a frame at 2560x1920, too slow to play.
- **Averaging the far textures was the native path's largest cost**
  (`mipmapping=off` saved 1.2 to 2 ms), the fragment shader fetching up to
  16 texels a pixel along the far ground; the meshes themselves cost
  about what `vertices=precise`'s polygons do, a millisecond or so more.
  The far ground is now drawn from averaged copies, a few lookups a pixel
  ([draw distance](draw-distance.md#the-meshes-mipmapped-copies)):
  at the draw distance's horizon in a wide window the averaging cost more
  than the rest of the frame.
- **Smooth edges cost 1.3 to 3.6 ms at 1280x960 and 5.5 to 6.6 at
  2560x1920**: with them the heaviest scene is 15 ms at 2560x1920, less
  than its frame cost without them before, and within a 60 Hz frame.

**A weaker GPU: the resolution.** On an Android tablet of 2000x1200
with an Adreno 618 (OpenGL ES 3.2), mission 1 level over the sea at the
modern preset's settings (`--frame-report 5`, its medians): the GPU is the
limit at the screen's whole size, its time falling with the pixels the
setting `resolution` draws ([settings](settings.md)); the game's own work
is some 2 ms a frame. At 25 and `console` the display's 60 a second is
the limit.

| `resolution` | drawn at | frames a second | frame | cpu | gpu |
|---|---|---|---|---|---|
| `100` | 2000x1200 | 16.8 | 58.3 | 13.6 | 38.3 |
| `75` | 1500x900 | 26.4 | 37.3 | 13.2 | 25.5 |
| `50` | 1000x600 | 56.8 | 17.8 | 7.9 | 13.2 |
| `25` | 500x300 | 59.9 | 16.7 | 8.4 | 10.8 |
| `console` | 400x240 | 59.7 | 16.7 | 8.5 | 10.4 |

At 100, `msaa=off` gave 25.6 a second (its resolve is not in the GPU's
time), `pixellighting=off` none faster, and the console preset 30, its
GPU 28 ms a frame.

### The CPU waiting for the GPU

PsyCross kept a copy of VRAM on the CPU and a texture of it on the GPU,
and kept them alike the slow way: any write of the game's to VRAM, a
16-entry palette loaded every game step in the flight, uploaded the whole
texture again (half a million words, four megabytes as 32-bit floats; its
bytes are 8-bit channels now, a megabyte), and every
frame stored was copied into VRAM's texture and read back from the GPU
twice, at the frame's store and at the game's `DrawSync`. Each made the
CPU wait for the GPU to finish the frame before. The frame was the
CPU's and the GPU's one after the other, not overlapping, and a faster
GPU or a lower distance did not give much back: the playtest's 90 frames
a second with `drawdistance=far` and 30 with `farther` on a fast GPU.

Now the texture is uploaded a rectangle at a time, as the game writes
them, and a frame stored stays on the GPU, read back into the CPU's copy
only where the game reads it (`StoreImage`, `MoveImage`), writes over part
of it, or draws a texture or palette from it. The flight does none of
these. Counted by `--log cost` in mission 4's combat at a display's 240
frames a second, every frame: no whole upload and no read-back, where
there were one and two; the vertices go into a buffer whose storage is
given up first (the GL need not wait for the draws from it), and the
display area is resolved from its multisampled target once, where it was
twice. The drawing itself is unchanged: the same commands to the GPU
(`--gpu-dump`), the same pictures (the picture tests).

Mission 1's start over the open sea at 1280x960 on the M1, the
console's frame rate, medians in milliseconds, other work running on the
computer, before and after:

| setting | before: frame | cpu | gpu | VRAM's uploads | read-backs | after: frame | cpu | gpu |
|---|---|---|---|---|---|---|---|---|
| default | 9.14 | 3.48 | 8.24 | 4.34 | 2.81 | 5.70 | 1.09 | 5.85 |
| `drawdistance=far` | 9.81 | 3.39 | 8.71 | 5.19 | 2.57 | 7.33 | 1.48 | 6.78 |
| `drawdistance=farther` | 12.38 | 4.46 | 9.88 | 6.80 | 2.09 | 10.68 | 2.48 | 9.67 |

The uploads and read-backs, some seven to nine milliseconds of the main
thread's a frame, are gone; the CPU's time is a third of what it was. What
is left of a frame is the GPU's (the swap waits for it): the far ground's
averaged textures most of all, which were later drawn from averaged
copies ([draw distance](draw-distance.md#the-meshes-mipmapped-copies)).

### The frame's CPU on Windows

A playtest of 0.6 on Windows (an RTX 5080, `drawdistance=farther`, a display
of 240 frames a second) had frames of about a microsecond of the main
thread for each vertex drawn, 23 ms at 24,000 vertices with the GPU's part
1 ms, where an M1 takes 0.08 µs a vertex. The report's CPU time could not
say where: Windows' thread times count in the system clock's 15.6 ms, and
a frame read 0, 15.6 or 31.2. `PsyX_ThreadSeconds` now counts the thread's
cycles there (`QueryThreadCycleTime`, at the time-stamp counter's rate,
measured once against the performance counter): a thread kept busy 2 ms
reads 1.99 ms on Windows, as on Linux and macOS. `--frame-report` has the
frame's parts in every build, the game's drawing to the swap, so a
player's log says which part takes the time.

PsyCross's part, measured by `tests/mesh.c` on CI's runners on the same
processor (an AMD EPYC 9V45), Mesa's software GL (llvmpipe) on both,
medians of three runs in milliseconds, for a frame of 4,000 quads (24,000
vertices):

| | Windows, MSVC | Linux, GCC | M1, Clang |
|---|---|---|---|
| built and parsed, projected into packets | 1.43 to 1.64 | 1.26 to 1.32 | 1.36 to 1.59 |
| built and parsed, as meshes | 0.32 to 0.34 | 0.23 to 0.26 | 0.29 |
| vertices uploaded, before | 0.51 to 0.54 | 0.12 | 0.04 to 0.09 |
| vertices uploaded, after | 0.05 to 0.06 | 0.12 | 0.04 to 0.08 |

MSVC's code costs a sixth to a third more than GCC's, not ten times. The
upload did cost Windows more: each table gave up the buffer's whole room
(3.4 MB, the 65,536 vertices it holds) and then wrote its vertices into
the new storage, a fresh 3.4 MB from the system each time; the vertices
are now given in one call of their own size (`glBufferData` with the
data), a tenth of the time there. And the frame no longer asks the GL
which framebuffer is bound (`glGetIntegerv`, twice a frame and more):
PsyCross keeps the bindings it makes. A GL that runs the commands on a
thread of its own, as NVIDIA's does with its "threaded optimization",
answers such a question only after that thread has run every command
before it, the game's thread waiting. The game's drawing compiled by
MSVC, and NVIDIA's GL itself, cannot be measured without the disc and the
GPU; the frame report's parts show them.

### The render target the window's size, and smooth edges on

The screen was drawn to a render target of all of VRAM and the wide
view's room, at the whole scale that gave the window a pixel or more for
each of the console's lines, and shown smaller. Now each display area the
game shows has a target the window's size: what is drawn is the window's
pixels one for one, at whatever scale fills it (four and a half at
1920x1080), and a window larger than 1,920 lines is drawn at its own size,
up to the GPU's largest texture
([architecture](architecture.md#resolution)). At a whole scale (1280x960)
the picture is the same pixels as before; at others it is drawn at the
window's resolution rather than shrunk from a larger one, which differs
in most pixels by less than a shade.

With it, `msaa=on` is the default: it fits in a 60 Hz frame on an
M1 at 2560x1920 in the heaviest scene measured, at 1280x960 it adds one
to four milliseconds, and its memory is four times the window's picture,
some 40 MB at 1280x960 for each of the game's two buffers, not
hundreds. On a slower GPU, or at a high
refresh rate in a large window, `msaa=off` gives the time back.

### Far ground filtered

With `bilinear=on` and mipmapping on, the far ground was averaged
from the nearest texels: each of the places it takes in the texture was
one texel, and as the ground moved each stepped from one texel to the
next at once, so the filtered far ground shimmered where the near ground
was smooth. Each place is now a bilinear tap, the four texels about it
weighed by nearness, each through its palette and within the face's part
of the texture, one place a texel along each way: a box of bilinear taps,
what a mipmap's trilinear filtering does for a texture that is a
palette's indices beside other textures in VRAM, where a mipmap cannot be
made. Drawn again a third of a texel nearer, a checker of single texels
changed by 15 (of 255) a pixel, where it changed by 43 averaged from the
nearest texels and 103 filtered alone (the `mesh-gpu` test).

Since then the far ground is drawn from mipmaps after all: copies of each
polygon's part of the texture, through its palette, made ahead of time
([draw distance](draw-distance.md#the-meshes-mipmapped-copies)). The GPU
samples those as `bilinear` says: with `on` trilinear and anisotropic, the
checker changing by 22 a pixel; with `off` each level's nearest texel, the
two levels about the pixel's size blended, 10 a pixel (1.0.2 filtered them
whatever `bilinear` said). A texture larger than a copy (over 64 texels
either way, few of the ground's) is averaged as above.

### The HUD's lines at the window's resolution

The console's lines are a pixel of its 320 by 240 wide, four of the
window's at 1280x960. With `thinlines=on`, the default, the HUD's lines in
the flight and the demo (the pitch ladder, the sight, the radar's frame
and lines, the tapes' marks) are half that, a whole number of the
window's pixels and at least one, in the console pixels the line covers:
in their middle, or, for a polyline of three or four points such as the
radar's frame, against the inside of the shape, so that the radar's frame
still meets its dark square on every side and its corners meet. Where
they are is the game's; the `radar` and `hud` tests check the frame
against the square at every window size. The menus' lines stay the
console's.

### The 2D sharp at every window size

The render target being the window's size, a pixel of the console's is
four and a half of the window's at 1920x1080 or 1440x1080. The 2D (the
HUD's text, numbers and pictures, the menus, the briefing) was drawn with
the nearest texel, so its texels were four pixels wide and five by turns:
letters of uneven strokes, the same letter another shape from one place to
the next.

With `sharpbilinear=on`, the default, a 2D primitive's pixel is the texels it
covers, each by its share of the pixel
(`PsyX_SetSharp2D`, [architecture](architecture.md#resolution)). A pixel
within one texel is that texel; one across the line between two texels is
their blend, so that every texel is as wide as the scale. Each texel is
looked up in its palette first, none is taken from outside the primitive's
own texels, and one the console does not draw has no share: the pixel is
drawn over what is behind it by the share of those that are, and a
see-through primitive is blended in the console's mode with that share.
Nothing moves: the primitives are where the game put them.

Measured on PsyCross's own drawing (the `mesh-gpu` test): a checker of
single texels at four and a half times has texels 4 and 5 pixels wide as
the nearest texel and 4.5 sharp (4.52 measured, a share under a 34th of a
pixel counting as none); sprites and upright quads, opaque, with texels
not drawn and see-through in each of the console's four modes, are at
every pixel within 1 of 255 of the blend of the cells the pixel covers.
At four times the nine pictures are the same bytes with it and without.

In the game, mission 1's turning flight (`tests/scripts/turn.txt`), a
frame every half second, with `sharpbilinear=on` and `sharpbilinear=off`:

| window | scale | frames the same bytes | pixels that differ in a frame |
|---|---|---|---|
| 1280x960 | 4 | 17 of 17 | none |
| 1280x720 | 3 (3.005 across) | 17 of 17 | none |
| 2560x1440 | 6 (6.009 across) | 17 of 17 | none |
| 1440x1080 | 4.5 | 3 of 17 (before the HUD is drawn) | 0.5% to 2.4% |
| 1920x1080 | 4.5 (4.507 across) | 3 of 17 | 0.7% to 3.2% |

and the briefing and its menus at 1440x1080 differ in 0.06% to 4.1% of a
frame's pixels, at 1280x960 in none. A frame of the flight has 47 to 122
such primitives, the menus up to 94.

It costs nothing to speak of: at 1920x1080 on an Apple M1 the canyon's
frame is 12.2 and 12.5 ms with it (two runs' medians) and 12.2 and 12.6
without, the GPU's part 10.8 and 10.9 against 10.7 and 10.9; the city's 7.0
and 7.1 against 7.0 and 7.0 (`tools/frametime.py`, which has
`sharpbilinear=off` among its settings).

Where the scale across or down is whole or within a 20th of it, the
nearest texel is taken as before, by the same arithmetic: there the texels
are even already, and blending would only soften a sprite placed between
pixels (a label that follows a target). A wide view's margins are whole
columns of the console's, so the scale across a 16:9 window is a 200th or
so from its height's (3.005 at 1280x720): one texel in two hundred a pixel
wider, left as it is. So the setting changes nothing in a window of a
whole scale, and it is on by default.

What it is for: the textured rectangles (the console's sprites) and the
textured quads that are upright rectangles of the screen with an upright
rectangle of their texture on them, drawn on screen and no smaller than
their texture, none of their corners one the 3D projected. Not the meshes
(theirs is `bilinear`), not what turns (a quad at an angle is the nearest
texel, as at a whole scale), and not what is drawn into video memory. With
`vertices=console`, where nothing says which quads are the 3D's, an
upright quad of the scene (a puff of smoke facing the camera) is taken as
2D too. On OpenGL ES 2 (the web) the shader has no derivatives and the 2D
stays the nearest texel.

## Shading per pixel, done

With `pixellighting=on`, the default ([settings](settings.md)), what the
game shades at a polygon's corners or by the face is worked out at each
pixel; how is in the [architecture](architecture.md#resolution). What the
game shades, and what it showed:

- **Two things are shaded as the game runs; the rest is baked.** Every
  face of the ground, the buildings and the other aircraft carries a
  colour of its own in the data, a shade its texture is multiplied by, and
  nothing works it out. The game's light is on one thing, the player's
  aircraft seen from behind, and its fog on the ground and the map's
  objects alone: the other aircraft and the missiles have neither.
- **The light.** For each corner of a face of that model the coprocessor
  lights a normal of the model's: three lights (the sun, from over one
  shoulder; one straight down and one straight up, which only one mission
  gives a colour) through a colour matrix onto a back colour, and the
  console runs the three or four colours evenly across the face. Per pixel
  the normal itself runs across the face, is made a normal's length again,
  and is lit by the same matrices with the same limits. At a corner that
  is the game's colour: over the test's flight, at each of 212 thousand
  corners the formula in floating point is within 0.99 of 255 of the
  coprocessor's colour, which cuts its fractions off. Between corners it
  is what the light makes of the surface there: half-way between two
  normals a right angle apart, the corners' colours give their mean,
  where the light on the normal between is a quarter brighter (152 and
  190 of 255 in the `mesh-gpu` test).
- **The fog is by the face, in 16 steps.** A far face of the ground has
  one of 16 copies of its palette, each a step nearer the fog's colour,
  chosen by the depth of its farthest corner, a step every 256 units from
  30,720; from 34,816 it is not drawn. The steps follow the faces, so the
  haze at the horizon is a zigzag of whole faces, each all of one step,
  and the ground ends in the outline of the last faces. The game fans some
  far quads in four to make the steps finer. Per pixel the fade
  is the same curve, `k (2 - k)` of the way to the fog's colour, of each
  pixel's own depth, from the first palette: one smooth band across the
  ground, ending in a line at the fog's end. At the depths of the game's
  steps a texel is the game's copy's colour to within one of the
  palettes' 32 shades (a third of one on average, the copies being worked
  out in whole shades).
- **A faded face loses its own colour in the game.** From its first step
  a face has the neutral colour for its own: the whole face turns
  brighter or darker where its farthest corner passes the fog's start, by
  a sixteenth for mission 1's sea (its faces' shade is 0x88 of the
  neutral 0x80) and by up to four tenths in mission 16's canyon, whose
  faces are shaded 0x5A to 0x7B. Per pixel the face keeps its colour and
  what fades is its texel times that colour, so nothing changes where the
  fog begins; the difference from the game's faded face is the face's own
  shade on what is left of its texture, none for a neutral face and less
  the deeper in the fog.
- **Why it is the default.** At the corners and at the game's steps it
  is the game's shading, and it only fills in between. The game's own
  drawing was finer than its faces: it cut a near face in four, again and
  again, and fanned the far ones, and the meshes are drawn uncut, so the
  shading by the face is coarser here than it was on the console; per
  pixel is the nearer of the two to what the console showed, and it is
  what the fog was made to look like. `pixellighting=off` keeps the
  corners' colours and the palettes' steps.
- **Older graphics drivers.** The fragment shader needs nothing the
  depths do not; on OpenGL ES 2 (the web) the fork says it cannot, and the
  port gives the corners' colours and the faded palettes: the console's
  shading, as with `pixellighting=off`.
- **It costs nothing to measure** ([below](#frame-cost)): a frame of
  the city or the canyon takes the same time with it and without, to
  within the tenth or two of a millisecond that two runs of one setting
  differ by. The light is a few multiplications on one small model, the
  fog a few on the far ground's pixels, and a pixel past the fog's end is
  dropped before its texture is looked up.

## Far textures and depths, done

Three things seen in play, with the ground, the models and the effects
all meshes: mission 16's river "looks terrible", mission 2's ground "still
readjusts" as the aircraft comes closer, and parts of an aircraft are
drawn in the wrong order (a nozzle over the wing). What they were:

- **The game has two pictures of the ground.** A face's record has two
  sets of places in its texture, and a far cell's face with bit 30 of its
  flags is drawn with the second: a half-size copy of the same picture,
  beside it in the texture page. It is the game's remedy for the far
  ground's glitter, the console taking the nearest texel. Two cells from
  the aircraft a face changes from the copy to the whole picture, twice
  as fine and not quite the same: the readjusting. Mission 2's mountains
  have the copies (70 faces change in the test's twelve seconds low over
  them), mission 12's hills none, which is why they looked stable; mission
  1's sea has none either, so the ground's tests never saw it. With
  `mipmapping=on` (or `off`) a face has the whole picture at every distance
  (no face changes: the `texels-far` and `texels-far-off` tests).
- **Which needs the far ground averaged.** PsyCross now averages a mesh's
  texture where it is drawn smaller than it is: a pixel that covers more
  than a texel, across or down, is the mean of the texels it covers, each
  through its palette, none from outside the face's own part of the
  texture. Texels the console does not draw take no part in the colour,
  and the pixel is drawn by the share of those that are. The means are
  made ahead of time, in mipmaps of a copy of each face's part of the
  texture ([draw distance](draw-distance.md#the-meshes-mipmapped-copies));
  a part larger than a copy takes the mean of up to 64 texels a pixel.
- **The river is a few bright texels among undrawn ones**, over the
  canyon's walls drawn again below the water's level, upside down: the
  reflection. Seen along the water a pixel covers tens of texels down and
  under one across, so the nearest texel is a bright line a pixel high
  wherever a row of pixels happens on a glint, other rows each frame; at
  four times the console's resolution, four times as many, finer: noise.
  It was so with `vertices=precise` too. Averaged it is a faint even
  sheen with soft glints near the aircraft (a quarter of the bright lines,
  the `far-picture` test).
- **Under the river, the background's colour.** Nine texels in ten of the
  water's texture are undrawn. On the console each frame begins with a
  fill of the screen in the mission's background colour, mission 16's a
  dark green, which the game asks for in its drawing environment
  (`SetDrawEnv` with `isbg`, a TILE in the packet after its mask setting);
  the river is that green with glints and the walls' reflection. PsyCross
  built the packet without the fill, so the water's holes kept what an
  earlier frame had drawn there, the HUD's lines and the walls smeared as
  the view moved. Its `SetDrawEnv` now builds the console's packet (the
  `unit` test, against the console's GPU dump); the fill is drawn as wide
  as a wide view, as any shape drawn to the display's edges, and counted
  (`PsyX_EnvFillCount`; the `settings` and `far-picture` tests).
- **The game's order is by a table of places, a face at its farthest
  corner's.** A part of an aircraft is a model of its own, and a face of
  one part can be at a nearer place than a face of another that is before
  it: in the title's demo the aircraft's nozzle is drawn over its wing,
  and with the look's view turned, a panel of the fuselage's far side over
  the near one. Hillsides sort wrongly the same way. It is the game's own
  order, the same with `vertices=precise` and on the console, only clearer
  at the window's resolution. With `depthbuffer=on` the meshes are drawn by
  their depths: what is not see-through is tested and written; of faces
  in one plane, which a depth cannot tell apart, the later of a model
  still wins, as in the game's order, each face tested a few millionths
  of its depth nearer than the one before it, and a map object a
  two-thousandth nearer than the ground it stands on. What is see-through
  (smoke, explosions, exhausts, the gun's rounds) is tested, writes
  nothing, and is drawn after the scene's other meshes, so that it is over
  everything behind it. The shadow, which lies in the ground, the rain and
  the stars stay in the game's order. The HUD and everything else of the
  console's is drawn as before and has no depth.
- **The earlier trouble with the depth test** ([above](#the-ground-done))
  was the console's polygons all at one depth among the meshes. Now only
  meshes that ask are tested, in runs of their own; the depths are cleared
  before each table's first; and a fragment writes its depth itself, the
  logarithm of its distance, so that a step of the 24-bit buffer is the
  same part of the distance near and far (under a millionth) and faces in
  one plane can be told apart by so little.

## Further out

As meshes the ground, the models and the effects can be drawn further out
than the console draws them, which the coprocessor's 16-bit depths would
not allow: `drawdistance=far` and `farther`, a Gameplay setting, off by
default ([draw distance](draw-distance.md), with what it costs a frame).

## Tests

- Shading per pixel: the lit model's corners within a shade of the
  coprocessor's colours and the ground's cells given to fade by the
  pixel, neither with `pixellighting=off`, and the two pictures (`pixellighting`);
  PsyCross's light and fog by the pixels, a corner's colour and the
  middle's, and a floor's fade row by row and its cut (`mesh-gpu`).
- The 2D sharp: sprites and upright quads by the pixels at four and at
  four and a half times (`mesh-gpu`), the flight's pictures with
  `sharpbilinear=off` the same at 1280x960 and another at 1440x1080
  (`picture-sprites`, `picture-sprites-between`), and the setting changed
  in a flight (`settings`).
- The picture finished: what a frame costs (`frame-time-city`,
  `frame-time-canyon`, printed; the full table by `tools/frametime.py`),
  the far ground filtered and averaged moving smoothly and the thin lines
  and boxes by the pixels (`mesh-gpu`), the pictures with `msaa=off`
  and `thinlines=off` (`picture-edges`, `picture-lines`), and the radar's
  frame meeting its square at every window size (`radar-WxH`, `hud-*`).
- Far textures and depths: mission 2's faces keeping their textures
  (`texels-far`, and `texels-far-console` for what the game does),
  mission 16's river (`far-picture`), the pictures with each setting off
  (`picture-far`, `picture-depth`), and PsyCross's averaging and depths by
  the pixels (`mesh-gpu`).
- The camera in floating point: the bends between the game's frames, with
  it and with the game's camera, for both kinds of controls (`camera`,
  `camera-expert`).
- The textures' moves (above) at zero for the ground (`texels`,
  `texels-high`) and for the buildings (`texels-buildings`), in the
  flights the tests fly; and the pictures drawn both ways alike
  (`ground-picture`, `models-picture`).
- The models' meshes at the places of the game's polygons, in their order
  (`models-mesh`).
- The effects: their motion (`motion-effects`), their pictures both ways
  (`effects-picture-combat`, `-rain`, `-debris`, `-stars`, `-look`), and
  PsyCross's lines and points by the trace and by the pixels (`mesh`,
  `mesh-gpu`).
- The `motion` test's bends, borrowed corners and flips, for meshes as for
  polygons; the target boxes' in the `hfr` tests.
- The look, widescreen at every shape, tall windows and `hud=edges`, as
  now.
- The game plays the same: the state logs of every mission and the
  campaign are unchanged, since only drawing changes.

## Generic

The meshes are PsyCross's, for any game on it; the motion trace and
`tools/motion.py` already are. What the game's functions hand PsyCross is
Alphaville's, and Bellissima's comments carry what is learned about the
game's data (the cells' and models' formats, the cuts) as it is found.

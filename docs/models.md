# Remastered aircraft models

What the game holds for each aircraft, what `model=remastered`
([settings](settings.md)) makes of it, and what is left. Everything here
is worked out from the player's own disc as the game runs: no model,
texture or list of vertices is part of the port. [Roadmap](roadmap.md).

## What the game holds

For each of the 24 aircraft the player flies, the flight loads one file
with two sets of models, and the menus another:

- **The model seen from behind** (`mdl_draw_lit`): what the player looks
  at for most of a flight. A body and up to seven small moving parts,
  each with a normal for every corner, lit by the sun as the aircraft
  turns ([native 3D](native-3d.md#shading-per-pixel-done)). It is made for
  one view: it has no faces below or ahead, so its body is an open shell
  (the A-4's has 60 edges with a face on one side only).
- **The whole model, near, middle and far** (`mdl_draw_gt`,
  `mdl_draw_ft`): what the replays, the views after a flight and
  `model=replay` draw. Complete from every side, with a fixed shade for
  each corner (the near one) or each face, no normals and no moving
  parts. The game draws the near one within 1000 units, the middle one
  to 3000 and the far one past that.
- **The hangar's model** (`mmdl_draw_gt`), in the menus' file: a body, the
  landing gear as a second model and a flat one under it, in coordinates
  some four times as fine as the near model's (the A-4's body is 263 faces,
  its gear 77; the F-4's 255 and 76). The model viewer of the
  [Extras](extras.md) has its own copies.
- The other aircraft of a mission come from the mission's file, with
  three models each in the same way. Mission 1's first has the player's
  A-4's box and 251 faces to its 255: a copy of its own, not the
  player's model.

The faces of each, counted from the disc by `tools/models.py` (USA
release):

| Aircraft | Body: faces | open edges | Moving parts | their faces | Near: faces | open edges | Middle | Far |
|---|---|---|---|---|---|---|---|---|
| A-4 | 238 | 60 | 6 | 24 | 255 | 3 | 169 | 92 |
| F-4 | 194 | 71 | 5 | 36 | 255 | 6 | 136 | 92 |
| KF-C7 | 209 | 41 | 2 | 8 | 257 | 0 | 111 | 86 |
| A-6 | 212 | 62 | 7 | 80 | 255 | 6 | 166 | 98 |
| F-16 | 179 | 53 | 6 | 38 | 253 | 0 | 164 | 100 |
| X-29 | 187 | 70 | 6 | 30 | 249 | 9 | 153 | 85 |
| A-10 | 187 | 96 | 4 | 20 | 238 | 6 | 190 | 88 |
| MiG-29 | 198 | 80 | 6 | 128 | 266 | 6 | 172 | 109 |
| F-14 | 200 | 52 | 6 | 124 | 248 | 18 | 171 | 116 |
| F-117A | 92 | 28 | 2 | 12 | 188 | 0 | 188 | 100 |
| R-M01 | 209 | 51 | 5 | 103 | 265 | 0 | 167 | 113 |
| EF-2000 | 186 | 45 | 5 | 33 | 252 | 0 | 163 | 92 |
| F/A-18E | 185 | 47 | 5 | 34 | 255 | 6 | 186 | 106 |
| Su-35 | 182 | 82 | 6 | 101 | 254 | 0 | 196 | 126 |
| YF-23A | 200 | 45 | 2 | 14 | 254 | 0 | 190 | 104 |
| F-22 | 194 | 34 | 5 | 40 | 192 | 0 | 152 | 84 |
| MiG-21 | 178 | 29 | 4 | 36 | 235 | 10 | 135 | 78 |
| SF-35 | 210 | 39 | 2 | 6 | 249 | 0 | 184 | 89 |
| Su-25 | 232 | 64 | 6 | 36 | 255 | 0 | 142 | 97 |
| TND-F3 | 159 | 72 | 6 | 165 | 268 | 0 | 149 | 110 |
| MiG-31 | 198 | 88 | 5 | 110 | 251 | 0 | 179 | 113 |
| SF-39 | 203 | 61 | 4 | 22 | 254 | 0 | 108 | 56 |
| F-15S | 209 | 58 | 5 | 50 | 255 | 0 | 166 | 88 |
| XFA-27 | 206 | 70 | 6 | 45 | 254 | 0 | 193 | 122 |

The body is 92 to 238 faces, the near model 188 to 268, the middle one
108 to 196, the far one 56 to 126. The near model is the most detailed
the flight has, and it is whole or nearly so (no open edge in 15 of the
24, up to 18 in the others).

**The two sets are separate models.** The body seen from behind is not
the near model with faces left out: of the bodies' 3352 vertices, 507 lie
at a place where the same aircraft's near model has one (the A-4: 4 of
152; nine aircraft: none). The A-4's are a few quarter units from the
near model's, all over it. So the gaps of the one cannot be filled with the
faces of the other: they would not meet along their edges. What each
lacks has to be worked out for it.

## What model=remastered does

It starts from the whole model, the complete one, and works out what
that lacks beside the model seen from behind:

- **Normals, and so the sun's light.** Each time the player's near model
  is drawn, a normal is worked out for every corner of its faces
  (`sun_prepare`, `flt_main_models.inc`): a face's own is across its
  first three corners; a corner's is the sum of the normals of the faces
  about its place, each as large as its face, vertices at one place
  counted as one (the model repeats a place where its texture changes).
  Where that is more than 60 degrees from the face's own (a wing's edge,
  the fin's root), the corner keeps its face's normal and the edge stays
  an edge. Over the 24 near models, 14,678 corners take the smooth normal
  and 4,142 their face's. The model is then lit as the game lights the
  other: the same light matrix turned into the aircraft's axes, the same
  colour matrix and back colour, in place of the fixed shades; per pixel
  with `shading=pixel`, at the corners by the coprocessor without.
- **Behind the aircraft, the whole model**, as `model=replay` draws it:
  complete from below and ahead, turned or not.
- **The near model at every distance.** Where the game changes the
  player's aircraft to its middle and far models (1000 and 3000 units
  from the camera, in a replay's far views), the near one is drawn, lit,
  so the aircraft does not change shape or shading there.

It needs `vertices=native`; with `precise` or `console` it is
`model=replay`. It is the player's aircraft only: the other aircraft
keep their models and their fixed shades.

What it measures (mission 1, an Apple M1; the `model-remastered` tests,
[testing](testing.md)):

- behind the aircraft, 105 to 149 of the A-4's 255 faces face the camera
  and are lit each frame; in a replay 105 to 157;
- a lit corner's colour by the formula in floating point is within 1.02
  of 255 of the coprocessor's (the normals are rounded to 4096ths, as the
  game's own are);
- in a replay of a 25-second flight the near model is drawn 408 times
  for the middle or the far one;
- the game's state is the same, digest for digest, as with
  `model=replay`;
- a frame costs the same: the main thread 1.4 to 1.6 ms with it, with
  `model=replay` and with `model=original` (1280x960, two runs each); the
  GPU's time differs more between two runs of one setting than between
  the settings.

## What drawing the whole model in the flight takes

- **The parts.** Seen from behind, the game draws the body (part 0) and
  the parts that hang from it at offsets from the file's head, turned by
  the controls: two by the airbrake, two by the pitch and roll (the
  elevators), two by the yaw (the rudders), two by the roll (the
  ailerons), two more by a value not yet understood, and one that does
  not turn. The whole model has those surfaces as fixed faces of its
  skin. `model=remastered` does not move them: that is what it still
  lacks beside `model=original`.
- **The exhaust.** The game draws it only with the model seen from
  behind, at the nozzles' places from the file's head, one or two
  engines; with the whole model behind the aircraft the port draws it
  after the model, as `model=replay` does.
- **The missiles** are not on the model. They leave from set points 30
  and 60 units to either side and 20 below the aircraft's place, the
  same for every aircraft.
- **The shadow** is a textured quad on the ground, its picture named in
  the file's head; it is not drawn from the model.
- **The HUD's damage display** has not been looked into here.

## What is left

In the order they look worth doing; none is promised.

1. **The moving parts on the whole model.** The parts' own models could
   be drawn at their offsets over the whole model, but its skin has the
   same surfaces fixed beneath them: at rest they would lie in one
   plane, and deflected the fixed one would still show. The fixed faces
   have to be found in the near model (by the parts' boxes at rest) and
   left out. Not tried; the two sets not sharing vertices makes the fit
   inexact, and it has to be looked at aircraft by aircraft.
2. **The other aircraft.** The same normals can be worked out for any
   near model; lighting the others changes how every enemy looks, and
   their near models could be drawn at every distance too (the
   player's far models are 56 to 126 faces where the near ones have
   some 250; the others' have not been counted).
3. **The hangar's model in the flight.** It is the finest the game has,
   some four times the near model's precision and a few more faces, but it is
   in the menus' file, which the flight does not load, and each line-up's
   file holds 16 of the 24 aircraft.
4. **Finer surfaces.** With normals at every corner the faces can be cut
   finer along curves that follow them, which rounds the outline; and the
   textures can be filtered, which
   `filtering=smooth` already does, or enlarged. Neither is started.

New models made for the port, from the real aircraft's published
dimensions, were weighed against this and set aside: they would need
every aircraft drawn anew, and the game's own models, completed, are the
game's look. A player who has a model of their own can use it, below.

## Your own model

A file `models/N.gltf`, `models/N.glb` or `models/N.obj` in the folder
of `alphaville.cfg` (the [README](../README.md) lists it for each system)
is drawn for the model of the player's aircraft number N; the port ships
none, and without a file the game's model is drawn. Where there are two
for one aircraft, the first of that order is read. N is the game's number
of the aircraft:

| N | | N | | N | | N | |
|---|---|---|---|---|---|---|---|
| 0 | A-4 | 6 | A-10 | 12 | F/A-18E | 18 | Su-25 |
| 1 | F-4 | 7 | MiG-29 | 13 | Su-35 | 19 | TND-F3 |
| 2 | KF-C7 | 8 | F-14 | 14 | YF-23A | 20 | MiG-31 |
| 3 | A-6 | 9 | F-117A | 15 | F-22 | 21 | SF-39 |
| 4 | F-16 | 10 | R-M01 | 16 | MiG-21 | 22 | F-15S |
| 5 | X-29 | 11 | EF-2000 | 17 | SF-35 | 23 | XFA-27 |

**glTF 2.0** (`.gltf`, its data in the file or in a `.bin` beside it,
or `.glb`, all in one), the format Blender and most 3D programs export.
What is read: the triangles of the file's scene (its default scene, else
its first), each node's meshes placed by the node's transform and its
parents' (a mirroring transform too); of each triangle list, strip or fan,
the positions, the normals and the colour: the vertices' (`COLOR_0`)
times the material's base colour factor, turned from glTF's linear
colours into the game's (sRGB). A mesh with neither colours nor a
material is light grey, as an OBJ's. The rest of the materials, skins,
morph targets and animations (the model is read as it stands), points
and lines, cameras and lights are passed over, and a file compressed
with Draco or meshopt is refused. Blender's exporter, with its default
"+Y Up", writes what is needed; vertex colours only where its options
include them.

**A texture.** The material's base colour texture is drawn on the
triangles that have it, by their texture coordinates (the set the
material names, moved, turned and scaled by `KHR_texture_transform` if
it has one), multiplied by their colour and lit as the rest of the
model:

- the picture is a PNG (any of its colour types and depths; not
  interlaced), in the file, in a data URI or a file beside it; a JPEG,
  WebP or KTX2 picture is not read, and the model is drawn without it;
- it is made 256 by 256 texels, whatever its size, a texture page of
  the console's (a larger picture averaged down, a smaller one each
  pixel repeated, so that its pixels stay squares): a place in it is a
  byte, as on the console;
- it is opaque (its alpha is passed over), and not repeated: a place
  past 0 to 1 is drawn at its edge;
- one texture a model: triangles whose material has another are drawn
  without one, in their colour;
- drawn by the nearest texel, as the game's textures, or blended with
  `filtering=smooth` ([settings](settings.md));
- lit per pixel with `shading=pixel` where the game lights the model it
  stands for (seen from behind, and `model=remastered`), on the triangles
  whose colour is white (no `COLOR_0`, the base colour factor 1, as most
  textured models are); others, and with a fixed light, by their corners.

A picture that is not read, triangles with another texture and places
past its edge are said in `Alphaville.log` (`models: models/0.gltf: its
texture is a JPEG, which is not read (PNG is)`); the game's output gives
the picture's size and the triangles drawn with it.

**Wavefront OBJ** (`.obj`), a text format every 3D program writes. What
is read:

- `v x y z`, a vertex, with an optional colour after it, `r g b` from 0
  to 1 (Blender's "vertex colours" on export); without one the vertex is
  light grey;
- `vn x y z`, a normal;
- `f`, a face of three corners or more (a polygon is cut into triangles
  about its first corner), each corner `v`, `v/vt`, `v//vn` or `v/vt/vn`,
  its corners anti-clockwise seen from outside.

Textures, materials, groups and lines are passed over: a model is its
shape and its vertices' colours.

**Both**: a file without normals is given smooth ones (each vertex the
sum of the faces about its place, each as large as its face). At most
21,845 triangles and 32,768 vertices.

**Axes and size.** An OBJ's: x to the right wing, y up, z to the tail
(the nose towards -z). A glTF's are the format's own: y up, the nose
towards +z (glTF's forward), the right wing towards -x; Blender's
exporter makes them from Blender's (the nose towards -y, z up). Any
unit: the model is scaled, the same on its three axes, so that its
length is the game model's, and placed so that the middle of its box is
the middle of the game model's. It turns with the aircraft about the
game model's own centre.

**Where it is drawn**: for the player's aircraft in the flight, seen
from behind (`model=original`: for the body, lit by the sun; the game's
moving parts are then not drawn) and as the whole model (`model=replay`
with a fixed light, `model=remastered` lit by the sun), and in the
replays, at every distance. It needs `vertices=native`. Not yet: the
hangar, the other aircraft, moving parts of its own, an OBJ's texture.
The game's
exhaust, shadow and missiles are drawn as with the game's model, at the
game model's places.

A file that cannot be used is named in `Alphaville.log`, with why
(`models: models/0.obj is not used: no faces (lines "f") in it`,
`models: models/0.gltf is not used: a file of its data (.bin) is not
there`); one that is read is named on the game's output, with its
vertices and triangles.

**One drawer.** The game's model, the game's whole model with its
normals worked out, and a file's model go through one place
(`model_draw`, `flt_main_models.inc`): it asks whether the model about to
be drawn is one of the player's aircraft's and has a file
(`model_replacement`; `src/game/models.c` reads it, an OBJ by its own
reader and glTF through [cgltf](https://github.com/jkuhlmann/cgltf), a
single header vendored in `extern/cgltf`, both into one structure), and
draws that (`model_replace`), fitted to the box of the game model it
stands for and placed by the same rotation and translation, as one mesh
by its depths; else the game's faces, lit by the sun or not. A texture
is not put in the console's video memory, which the game fills, but kept
as a texture of PsyCross's own in true colour (`PsyX_CreateRGBATexture`,
as the movies' frames are), named for the mesh's textured triangles by a
packet before it (`DR_PSYX_TEX`) and let go by one after it; its PNG is
read by `src/game/png.c`, inflated by miniz (libchdr's).

## Adding an aircraft

Not built: what an aircraft is to the game, and how one more could be
added from data and a model file. The names are Bellissima's.

**What the game has for each of its 24.** An aircraft is a number, 0 to
23, used as an index everywhere; nothing is a record of its own:

| What | Where | Size |
|---|---|---|
| its name | `menu_obj_name_tbl` (the first entries of the names of everything) | a string |
| how it flies: hit points, the roll, pitch and yaw rates and limits, the speed's loss and the acceleration, a HUD kind | `plr_ac_specs` (`PlrAcSpec`) | 13 words |
| its weapons and gun: the missiles carried (bits 12 to 15: 64, 72, 80 or 88), two or four rails (bit 24), the gun's flash (bits 28, 29), bits passed to its missiles | `plr_ac_flags_tbl` | a word |
| the hangar's stat bars | `acsel_stat_tbl` | 7 bytes |
| its price (bought at 20 times, sold at 10 times) and its points | `menu_obj_value_tbl`, `debrief_points_tbl` | a number each |
| the flight's models and texture: the head (engines, nozzles, shadow's picture, the parts' offsets), the model seen from behind, the three whole models, a texture | the archive's entry 30 + N (`sys_load_flight`, `PlrModelHead`) | a file |
| the hangar's models and texture: body, gear, flat shadow, a 128 by 256 texture | the archive's entries 4 and 5, one a line-up | part of a file |
| the HUD's block for it (its messages and pictures) | the HUD's data, by `obj_table[0]->model` (`hud_init`) | 20 bytes and what they point to |
| its picture in the records' list | `rec_sorties_icons` | a sprite |

**Where the number 24 is fixed.** The game offers 16 at a time: a
line-up is a list of 16 numbers (`menu_ac_order_0`, `menu_ac_order_1`,
chosen by the save's `ac_set`), and what the save keeps is by the place
in the line-up, not by the aircraft: `ac_owned[16]` and `ac_seen[16]` in
the campaign's slot, `ac_flown` by aircraft in the shared record. The
hangar holds 32 models, two for each of the 16 (`mmdl_aircraft`), the
shop offers by place (`shop_offered`), a mission's reward and the aces'
aircraft name places (`debrief_new_ac`, `menu_mission_reward_tbl`,
`debrief_ace_ac_tbl`), a wingman's aircraft is a place (`SupOrder`).
`flt_init_player` takes any number from 24 up for 1, the F-4.

**The extension point.** An added aircraft is a number from 24 up and a
folder of the player's, `aircraft/NAME/`, with a text file of what the
tables above hold and a model:

```
name=...            the name shown
like=4              the aircraft whose flight file, HUD block and sounds it borrows
hp=... roll=... pitch=... yaw=... speed=... accel=...    PlrAcSpec's fields
missiles=64 rails=2 gun=0                                plr_ac_flags_tbl's bits
stats=a,b,c,d,e,f,g                                      the hangar's bars
price=...
place=15            the place of the line-ups it takes, or "free" (below)
model.gltf          its model (a format above)
```

and the steps, in the order they can be built and tested:

1. **The tables behind one function each.** The port replaces game
   functions already; every reader of the tables above gets its number
   through a small function of the port's (`aircraft_spec(n)`,
   `aircraft_flags(n)`, `aircraft_name(n)`, ...) which gives the game's
   entry for 0 to 23 and the folder's for the rest. With no folder the
   game is the console's, state for state: the state tests hold it.
2. **The flight.** `sys_load_flight` loads the file of `like` for an
   added aircraft: the head, the HUD's block, the exhaust and the shadow
   are then a real aircraft's, and the model drawn is the folder's, by
   the drawer above (it already stands in for a game model, fitted to its
   box). `flt_init_player`'s limit of 24 goes through the same function.
3. **The hangar.** Its drawer (`mmdl_draw_gt`) is given the folder's
   model for an added aircraft, on the gear of `like`; the stat bars and
   the name come from the functions of step 1. The hangar's drawing of a
   file's model is not built yet for the game's own aircraft either.
4. **Owning it.** The save has 16 places. The simple way keeps the save
   as it is: an added aircraft takes a place of a line-up (`place=15`
   stands in for that line-up's last aircraft, bought and unlocked as it
   is). A seventeenth place needs the save's lists grown, and with them a
   save file of the port's own beside the memory card's, which the
   roadmap keeps as the console's; that is a decision, not a step.
5. **A build option**, `ALPHAVILLE_AIRCRAFT`, off by default, around
   steps 1 to 4, until playtests say the console's game is untouched
   without a folder; the functions of step 1 then stay and the option
   goes.

**Not known yet**: which words of `PlrAcSpec` are what in the units a
player would write (two fields are still unnamed); what in the HUD's
block differs between aircraft, and whether the radar's and the damage
display's pictures do; the points table's use. Each is a note for
Bellissima before step 1.

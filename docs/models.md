# Your own aircraft models

For modders: a model file of your own is drawn for the game's model of
the player's aircraft. Alphaville ships none; without a file the game's
model is drawn.

## The file

Put `models/N.gltf`, `models/N.glb` or `models/N.obj` in the folder of
`alphaville.cfg` (the [README](../README.md) lists it for each system).
N is the game's number of the aircraft; where there are two files for
one aircraft, the first of that order is read.

| N | | N | | N | | N | |
|---|---|---|---|---|---|---|---|
| 0 | A-4 | 6 | A-10 | 12 | F/A-18E | 18 | Su-25 |
| 1 | F-4 | 7 | MiG-29 | 13 | Su-35 | 19 | TND-F3 |
| 2 | KF-C7 | 8 | F-14 | 14 | YF-23A | 20 | MiG-31 |
| 3 | A-6 | 9 | F-117A | 15 | F-22 | 21 | SF-39 |
| 4 | F-16 | 10 | R-M01 | 16 | MiG-21 | 22 | F-15S |
| 5 | X-29 | 11 | EF-2000 | 17 | SF-35 | 23 | XFA-27 |

## Formats

**glTF 2.0** (`.gltf` with its data in the file or in a `.bin` beside
it, or `.glb`), as Blender exports it with its default "+Y Up". Read:
the triangles of the default scene (else the first), each node placed by
its transform and its parents'; positions, normals, vertex colours
(`COLOR_0`) times the material's base colour factor, and the base colour
texture. Skins, morph targets, animations, points, lines, cameras and
lights are passed over; Draco or meshopt compression is refused.

**Wavefront OBJ** (`.obj`): `v x y z` with an optional colour `r g b`
from 0 to 1 after it, `vn x y z`, and `f` faces of three corners or
more (`v`, `v/vt`, `v//vn` or `v/vt/vn`), anti-clockwise seen from
outside. Textures, materials and groups are passed over.

**Both**: a vertex without a colour is light grey; a file without
normals is given smooth ones. At most 21,845 triangles and 32,768
vertices.

## Axes and units

An OBJ: x to the right wing, y up, the nose towards -z. A glTF: y up,
the nose towards +z, the right wing towards -x (Blender's exporter turns
Blender's axes into these). Any unit: the model is scaled, the same on
its three axes, so that its length is the game model's, and its box's
middle is put at the game model's box's middle.

## Texture

A glTF material's base colour texture, a PNG (any colour type and
depth, not interlaced) in the file, in a data URI or beside it. It is
made 256 by 256 texels, opaque and not repeated (places past 0 to 1 are
drawn at its edge); one texture a model. It is multiplied by the
triangles' colour, drawn by the nearest texel or blended with
`filtering=smooth` ([settings](settings.md)), and lit per pixel with
`shading=pixel` where the game lights the model it stands for (the body
seen from behind) on triangles whose colour is white. JPEG, WebP and
KTX2 pictures are not read.

## Where it is drawn

For the player's aircraft in the flight, seen from behind
(`model=original`, lit as the game lights that model; the game's moving
parts are then not drawn) and as the whole model (`model=replay`, with
the game's fixed shading), and in the replays, at every distance. It
needs `vertices=native`. Not the hangar or the other aircraft. The
exhausts, shadow and missiles stay at the game model's places.

`Alphaville.log` names a file that cannot be used and why, and what of a
file is passed over (`models: models/0.gltf: its texture is a JPEG,
which is not read (PNG is)`); the game's output names a file that is
read, with its vertices and triangles.

`src/game/models.c` reads the files (glTF through
[cgltf](https://github.com/jkuhlmann/cgltf), vendored in
`extern/cgltf`), `src/game/png.c` the textures;
`src/game/replace/dat00/flt_main_models.inc` draws them
(`model_replace`).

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
   `model_replace` (it already stands in for a game model, fitted to its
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

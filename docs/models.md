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

A file replaces one of the game's 24 aircraft; an aircraft of its own,
a 25th, is not built. The game knows an aircraft only as a number, 0 to
23, an index into tables (its name, `plr_ac_specs` for how it flies,
`plr_ac_flags_tbl` for its weapons, `acsel_stat_tbl` for the hangar's
bars, the archive's entry 30 + N for its flight models), and its save
keeps 16 places of a line-up, not aircraft. One more would need those
tables read through the port's own functions and a place in a line-up;
the names are Bellissima's.

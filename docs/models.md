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
game's look.

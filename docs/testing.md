# Testing

A development build (`-DALPHAVILLE_DEVELOPMENT=ON`,
[releases](release.md#development-builds)) has tests for `ctest`. Most play
the game, so they need your disc image; they run it on the game's own time
(`--fast`), hidden and silent, and check what it prints, not what it shows.

```
cmake -S . -B build-dev -DALPHAVILLE_DEVELOPMENT=ON
cmake --build build-dev -j
cd build-dev
ALPHAVILLE_TEST_DISC="path/to/Ace Combat 2 (USA).cue" ctest -j4
```

Without `ALPHAVILLE_TEST_DISC` the game's runs are skipped. Each run has a folder of
its own for the settings and the memory card (`tests/work/<test>/` in the
build folder, through `ALPHAVILLE_PREFS`), so your own saves are never
touched; the game's output is kept there as `output.txt`.

| Test | What it plays | What it checks |
|---|---|---|
| `campaign` | the campaign from a fresh start, the first choice of every menu, each flight won five seconds in (`--finish won:5 --press cross:3,start:5`) | the missions end in the campaign's order through its first branches, with the landings of 15 and 30, then the ending, the title and a new campaign's first mission |
| `mission-N` | mission N from the FREE MISSION list, the same way (`--mission N`) | it ends as won |
| `fly-N` | mission N's flight, without the briefing and the menus (`--mission N --fly`) | it ends as won |
| `radar-WxH` | mission 1's flight in a window of that size (`--window WxH`): 320x240 to 1280x960, 1000x750, a square 960x960 and a tall 720x1280 (rows above and below), and the wide 1920x1080 and 2560x1080 | a frame of it (`--shots`): the radar's green frame meets its dark square on every side (`tests/radar_edges.py`) |
| `widescreen-on`, `widescreen-off`, `widescreen-tall`, `widescreen-tall-off`, `widescreen-square`, `widescreen-32x9`, `widescreen-48x9` | mission 1's flight in a 1920x1080 window, with `widescreen` set so (`SETTINGS` in `tests/run.cmake`); and in 720x1280, 960x960, 3840x1080 and 5760x1080 windows | a frame of it: the wide view's margins at both sides, or its rows above and below, show the world, almost no pixel black; `off`, the window outside the 4:3 picture is black, beside it in a wide window and above and below it in a tall one (`tests/wide_edges.py`) |
| `map-grid` | mission 1's flight in a 5760x1080 window | the largest box of ground the map was drawn from, at every heading (a development build tries them all), stays inside the game's grid of 32 columns and 23 rows (`tests/map_grid.py`) |
| `hud-center`, `hud-edges`, `hud-center-tall`, `hud-edges-tall` | mission 1's flight in a 1920x1080 and a 720x1280 window, with `hud` set so | a frame of it: the fuel and the damage display's label at the console's places (`center`) or moved to the window's corners by the margins (`edges`), and the radar's frame meeting its square where it moved (`tests/hud_edges.py`) |
| `pad-script` | mission 1's flight, its left stick pushed for a second by the script's own game controller (`--script tests/scripts/pad-pitch.txt --log state,camera`) | the game takes that controller, the aircraft turns with the stick and not before, and the cockpit looks where the aircraft points (`tests/pad_script.py`) |
| `look` | mission 1's flight in the modern preset, the look, R3, L3 and △ held (the aircraft rolled meanwhile) and tapped, from the cockpit and from behind (`tests/scripts/look.txt`); and again with only what changes the game (`look-baseline.txt`) | the view turns as each asks, comes back when let go, turns to the target while △ is held, gradually there and back, rolled as the aircraft rolls, and the target stays; △ tapped picks the next one; the HUD's middle moves with the aircraft's nose and is not drawn far from it; the radio's message stays on the screen, and behind the aircraft the speed and the altitude; a target the game's camera does not see is boxed; behind the aircraft, the aircraft is drawn where the turned view shows it, and from ahead its faces' backs too; the game's state the same in both runs, frame by frame (`tests/look.py`) |
| `hfr` | the same flight as `look`, three frames drawn for each of the game's (`--draws 3`), and again with one | three frames for each update, and the game's state and its camera the same in both runs, update by update; the camera the frames are drawn from (`--log drawn`) a third of the way further each frame between two updates, unless the view cut (the look back), never in the same place twice while it moves; the other aircraft, the missiles and the rounds nearly all placed between; the HUD's first target box and its ladder's heading and roll a third of the way further each frame too, a box jumping only where the view cuts; the box where it is drawn, with its part of a pixel, within 0.15 of a pixel of the line through the frames before and after for nine frames in ten (0.07; its whole pixel is 0.5 off); behind the aircraft with the view turned, the aircraft drawn turned on the frames between an update's as on its own (`tests/hfr.py`) |
| `hfr-combat` | mission 1's flight, the gun held, a missile every second and a half, turning (`tests/scripts/combat.txt`), three frames for each update and one | the same rules: the HUD works out what the game reads (the target's grade, its distance from the sight) as it draws, and the frames between leave it |
| `motion-effects` | the same flight to its thirteenth second, four frames drawn for each of the game's, traced from the first missile on (`--trace-motion`) | the gun's rounds and the smoke, as meshes, each followed by its slot: of those moving under four pixels in two frames, nine in ten bend from the line through the frames before and after by no more than a fifth of a pixel (0.08; 0.5 as the game's packets), none drawn at another thing's vertex or at a whole pixel (`tests/motion.py effects`) |
| `effects-picture-combat`, `-rain`, `-debris`, `-stars`, `-look` | mission 1's combat flight; missions 23 (rain) and 28 (whose first targets blow up in pieces) flown the same; mission 16 (stars) flown by `turn.txt`; and the `look` test's flight, from behind the aircraft (its exhausts); each in a 1280x960 window, a frame every half second (`--shots`), with the effects as the game's lines, tiles and polygons over the ground and the models as meshes (`--effects-polygons`) and with the default | the two runs' pictures: in three frames of four under 0.3% of the pixels differ by more than a shade (0.1%), and in none more than 35% (21%: the frames with a missile's smoke around the camera, which the coprocessor squeezes onto the screen and a mesh draws as large as it is); the flight's kinds of effects were given as meshes, each with a packet (`tests/effects_picture.py`) |
| `motion`, `motion-precise` | mission 1's flight, rolling and climbing (`tests/scripts/turn.txt`), four frames drawn for each of the game's, each polygon's corners on the screen traced (`--trace-motion`); with the ground and the buildings as meshes (the default) and as the game's polygons (`vertices=precise`) | the sky's, the ground's and the buildings' corners, where they are drawn between the console's pixels (a mesh's corner behind the camera aside), bend from the line through the frames before and after by no more than a fifth of a pixel for nine in ten of them, at the updates' frames and between; none is drawn at another thing's vertex, and none goes in and out of perspective (`tests/motion.py`, `tools/motion.py`) |
| `camera`, `camera-expert` | the `motion` test's flight twice, with the meshes' camera kept in floating point (the default) and with the game's (`--camera-game`), traced; with the game's expert controls too (`--expert`), whose aircraft's attitude is a matrix | between the game's frames nine in ten of the ground's, the buildings' and the other aircraft's corners bend by 0.03 of a pixel at most, and by less than half of what the game's camera bends them; at the game's frames by no more than with it; the player's aircraft seen from behind bends as with the game's camera, being carried by it; no frame fell back on the game's camera, and the cameras were made of the player's attitude with the expert controls, of whole angles without (`tests/camera.py`) |
| `hfr-replay` | mission 1's flight won five seconds in, then its replay, which loops through the replay's views, four frames drawn for each of the game's, and again with one (`--finish won:5`) | four frames for each update; the game's state, the replay's own with it, and its camera the same in both runs; from the replay's start (`--log drawn`), the camera, the player and the first other actor that moves a quarter of the way further each frame between two updates, not standing still and then jumping, but where the recording loops or the view changes; the things of the recorded frames nearly all found in the frame before and placed between (`tests/hfr_replays.py`) |
| `hfr-demo` | the title's demo, which plays some 100 seconds after the start, the same way | the same, for the camera and the player (no other actor moves in it) |
| `motion-replay` | the same replay, traced in its third loop, where the camera circles the aircraft close by (`--trace-motion`) | the ground's, the sky's and the aircraft's corners bend by no more than a fifth of a pixel for nine in ten of them, as in `motion`, and none of the aircraft's corners is drawn at the game's whole pixel for want of its vertex: the models are meshes (`tests/motion.py ground,sky,objects`) |
| `texels`, `texels-precise` | mission 1's flight, diving from its height to low over the ground and flying level there (`tests/scripts/low.txt`), four frames drawn for each of the game's, traced (`--trace-motion`); with the ground as meshes (the default) and with `vertices=precise`, the game's polygons | places in the ground's textures, where they are drawn, bend from the line through the frames before and after by no more than 0.15 of a pixel for 99 in 100 of them; none jumps as its polygons change (under 0.05 of a pixel: 0 of a million places), every face of the ground was given as a mesh and every mesh drawn; with the game's polygons, cut finer as they come closer, they jump by no more than 2.5 pixels, 0.4's 2.4 and a little (`tests/texels.py`, `tools/motion.py --texels`) |
| `texels-high` | mission 1's flight, climbing past 15000 units, where the game draws the high ground's pattern, and the nose pushed down onto it (`tests/scripts/high.txt`), four frames for each of the game's, the frames up there traced | the high ground as meshes: no place in its textures jumps (under 0.15 of a pixel), where its far quads go from fanned in the fog to whole (`tests/texels.py high`) |
| `texels-buildings`, `texels-buildings-precise` | the title's demo, whose recording flies low through a city, four frames drawn for each of the game's, the frames between two cuts of its camera traced; with the default and with `vertices=precise` | places in the buildings' textures: as meshes none jumps as its polygons change (under 0.05 of a pixel: 0 of 42 thousand places), every face was given as a mesh and every mesh drawn; with the game's polygons, cut as the ground's are, they jump by no more than 35 pixels (30, for 700 places of 35 thousand) (`tests/texels.py buildings`) |
| `ground-picture` | the same flight in a 1280x960 window, a frame every half second (`--shots`), with `vertices=precise` and with the default | the two runs' pictures: while the aircraft climbs, the ground far below, under 0.5% of a frame's pixels differ by more than a shade (0.03%); over the high ground and diving back to the sea, under 15% (8%, where the game's polygons are cut and its near ones dropped). A mesh that does not cover what was drawn before it, or far cells left out, fails the first (`tests/native_picture.py`) |
| `logic-N` | mission N's flight, the gun held and missiles fired (`tests/scripts/combat.txt`), with `logic=display` and logic steps of 1 (`--logic-dt 1`), and again with the console's logic (`--log state,clock`) | the game's state the same in both runs, and the game's step counts at the same multiples of 30 and set by the game to the same values at the same times on the logic's clock ([architecture](architecture.md#the-clock)); a logic step and a frame for each of the game's steps (`tests/logic.py`) |
| `campaign-logic` | the campaign as `campaign` plays it, with `logic=display` and logic steps of 1 | the same missions in the same order, to the ending and a new campaign |
| `logic-half`, `logic-144`, `logic-slow` | mission 1's flight with logic steps of a half (60 a second; the `look` test's flight), 5/24 (144 a second) and 3/2 (20 a second; the `hfr-combat` test's flight), and again with the console's logic | the game's state and its camera the same in both runs: the game's own step runs once for each game step the clock completes; the step counts at the same multiples of 30 and set to the same values, in the same order, each within a game step (a 30th of a second; a logic step if longer) of the console's time; the logic steps add up to the game's; with half steps, a frame drawn for each, the update's at share 0 and the one between at a half, the camera half the way further each frame unless the view cut |
| `logic-replay`, `logic-demo` | mission 1's flight won four and a half seconds in and its replay, and the title's demo, with `logic=display` alone, which steps by halves under `--fast` | the same, through the flight's end, the replay's loops and the demo |
| `events-144`, `events-half`, `events-draws` | mission 1's combat flight with logic steps of 5/24, mission 4's (where the warning tone sounds) with steps of a half, and mission 4's with three frames drawn for each of the game's steps (`--draws 3`), each again with the console's logic (`--log events`) | what the game does at a time ([architecture](architecture.md#what-the-clock-runs)) is the same in both runs and in the same order: the player's track logged, the radio's messages and banners, the ends of their holds, an alarm's second sound; each within one logic step of its time with the console's logic (at the same time with `--draws`); the track logged by the clock, not by the game's step; nothing done by a frame between (`tests/events.py`) |
| `look-replay` | the same, with `model=replay` | the same, but behind the aircraft, turned or not, its whole model drawn, and no faces from the back |
| `sprite-pages` | mission 1's flight | its GPU commands (`--gpudump`): no textured sprite reads past its 256x256 texture page, as none does on the console (`tests/sprite_pages.py`) |
| `subpixel`, `subpixel-precise` | mission 1's flight in a 1280x960 window; with the default, and with `vertices=precise`, where the ground's vertices too are found again where they were projected | at least 80% of the polygon vertices drawn are drawn where they were projected, between the console's pixels (a mesh's are), at least 80% of the polygons have their textures in perspective, and at most 1% have part of their corners projected (`tests/subpixel.py`) |
| `subpixel-near`, `subpixel-precise-near` | the title's demo, to its low flight over the city; with the default and with `vertices=precise` | the same, near the ground: no more than 1% of the polygons drawn with part of their corners projected, whose textures would flicker (`tests/subpixel.py`) |
| `throttle` | mission 1's flight in the modern preset, the right trigger half pulled, let go, then pulled all the way (`tests/scripts/throttle.txt`, `--log speed`) | half pulled, the speed rises at the pull's share of the full pull's rate; let go, it comes back toward cruising (`tests/throttle.py`) |
| `map-resize` | mission 2's flight with `hud=edges`, the window resized tall, wide, then taller, the map shown (□ held) after each (`tests/scripts/map-resize.txt`) | no drawing off screen copied into VRAM past its edges: the map's area, moved to the window's corner, is drawn on screen |
| `models-mesh` | the `look` test's flight, two frames drawn for each of the game's, with `vertices=precise` (the models the console's polygons) and with the default (meshes); both traced (`--trace-motion`) | the polygons of the player's aircraft seen from behind and of the other models: every face was given as a mesh and every mesh drawn; a polygon the game draws is a mesh with its texture, within three pixels, but for 4 in 100 at most (a face nearly edge-on, which faces the camera by its corners' whole pixels and not by their places); a mesh the game does not draw covers under 64 square pixels (the faces the game leaves out when their corners' pixels fall in a line, three quarters of a far aircraft's); those drawn both ways are in the same order but for 4 in 100; a mesh's corner is within the trace's hundredth of a pixel of where the geometry coprocessor projected the same vertex for the models placed in the world, and for half and more of the aircraft's seen from behind, the rest within a pixel and a half (the look's turn, which the coprocessor's path rounds to quarter units) (`tests/models_mesh.py`) |
| `models-picture`, `models-picture-replay` | the `look` test's flight, and mission 1's flight won five seconds in with its replay, whose camera looks at the aircraft from close by, in a 1280x960 window, a frame every half second (`--shots`), with the models as the game's polygons over the ground as meshes (`--models-polygons`) and with the default | the two runs' pictures: under 0.05% of a frame's pixels differ by more than a shade (0.014%), under 0.3% in the replay (0.1%), and under 1.5% while the look turns the view behind the aircraft (0.8%: the aircraft's edges, where the coprocessor's path rounds the turn); every face of the models was given as a mesh. An aircraft not drawn, or without its light, is 2% and more (`tests/models_picture.py`) |
| `mesh` | no game, no disc and no window: PsyCross's meshes ([architecture](architecture.md#resolution)), 600 triangles and quads of every polygon code projected by the geometry coprocessor into the console's packets and given as meshes, in both display buffers and with a drawing offset (`tests/mesh.c`) | by the motion trace: the same polygons in the same order, each mesh's corner within the trace's hundredth of a pixel of the projected vertex; a quad crossing the near plane still a polygon of four corners, those behind the camera written where their lines through it meet the screen's plane; a packet drawn two scenes late draws nothing; 100 lines and 100 points of a mesh at their ends' projected places, with their vertices; a packet nudged by a part of a pixel drawn there in the next scene and not in the one after |
| `mesh-gpu` | the same in a hidden window at four times the console's resolution (skipped where no window opens): 400 textured, shaded quads drawn both ways, then a quad of ground from far ahead to behind the camera, drawn after a polygon of the console's over the whole screen and a see-through one | the two pictures differ in less than 1% of the pixels covered; the quad behind the camera covers the screen below its far edge, clipped at the near plane where the coprocessor projects nothing, and covers the polygon drawn before it, which shows above it (no depth is tested); a mesh's line and point cover as many pixels as the console's line and one-pixel tile at the same place, and a line from before the camera to behind it is drawn to the screen's edge; and the time a frame of 4000 quads takes each way, printed |
| `unit` | no game and no disc: the port's own code (`tests/unit.c`) | the settings folder, the memory card's files, the console's addresses in the game's memory, `controls.cfg`, as a player writes it, as written with the defaults, and with each preset, and the logic's clock: with steps of 1 the game's own tests on its counts, and with steps of 1/2, 5/24, 1/4, 1/8, 3/5, 3/2 and 5/4 each time crossed once, in the step that holds it, the steps adding up to the game's exactly; and the times it opens for converted code (`src/game/timed.c`): over a game that pauses and sets a count, each time done once, by the clock in the step that holds it with steps shorter than the game's, by the game's own step with steps of 1 |

Every run of the game fails on a crash (every build writes its stack, as
`alphaville: crashed`, [the log](release.md#the-log)) and on a report from AddressSanitizer.

On an Apple M1 the whole suite takes about four minutes with `-j4`; the
campaign is the longest. The game's time does not depend on the computer's
speed: two runs end their missions at the same seconds.

## With the sanitizers

`-DALPHAVILLE_ASAN=ON` builds everything, the game's C included, with
AddressSanitizer, which stops a run at the first read or write outside an
object: what a 64-bit host most often meets in code written for the
console's 32-bit layout ([Bellissima's notes on porting](https://github.com/phoenix-nagase/bellissima/blob/main/docs/port.md)).
The game's uninitialised variables are each defined once, in its
`commons.c`, which is compiled without `-fcommon` so that AddressSanitizer
guards them too (`cmake/Game.cmake`).

`-DALPHAVILLE_UBSAN=ON` adds UndefinedBehaviorSanitizer: an index past an
array's declared end, a value its type cannot hold, a negative value
shifted, a null pointer used. Each is reported once where it happens and
the run goes on; a test fails on any report. Alignment is not checked: the
game's records with pointers keep the console's 4-byte placement, which
x86-64 and ARM64 read and write as they are.

```
cmake -S . -B build-san -DALPHAVILLE_DEVELOPMENT=ON -DALPHAVILLE_ASAN=ON -DALPHAVILLE_UBSAN=ON
cmake --build build-san -j
cd build-san
ALPHAVILLE_TEST_DISC="path/to/Ace Combat 2 (USA).cue" ctest -j6
```

On an Apple M1 the suite then takes about six minutes. A report in the
game's C is fixed in Bellissima, in a form that builds the same bytes for
the console; one in PsyCross, in PsyCross.

## Checks in CI

CI has no disc, so it runs what needs none, in a development build on Linux
under both sanitizers (`.github/workflows/build.yml`, the Checks job): the
`unit` test, and
Bellissima's `tools/hostlint.py`, which lists the game's C that reaches into
records by the console's offsets, strides or sizes, wrong on a 64-bit host.
What it reported before and was found harmless is in
`tests/hostlint-baseline.txt`, each with why; anything else fails the job.
Run it on a build of your own with:

```
cmake -S . -B build-dev -DALPHAVILLE_DEVELOPMENT=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build-dev -j
git -C extern/bellissima submodule update --init tools
python3 extern/bellissima/tools/hostlint.py --baseline tests/hostlint-baseline.txt build-dev
```

It needs clang. A new finding is read, then fixed in Bellissima or, if it
is harmless, added to the baseline with the reason.

# High refresh rate: the plan

Released in 0.4: steps 1 to 5 below (`framerate=interpolation` draws the frames
between, the camera, the player, the other aircraft, the missiles, the
gun's rounds and the map's scroll placed between their last two poses, and
the HUD's boxes, ladder and radar drawn from them). Step 6, the demo and
the replays, done for 0.5 ([roadmap](roadmap.md)); and in the flight the
player's shadow placed between too. Since 0.6 the flight's missiles and
rounds, and its debris, smoke and explosions, are drawn from the finer
state the logic's clock keeps of them
([architecture](architecture.md#amounts-per-step)), not placed between
two poses, and so are a recording's debris, smoke and explosions; its
missiles and rounds are as below. With `framerate=deltatime` the player's
aircraft and the camera that follows it are not placed between two poses
either while the player flies: they are the logic's own of each frame
([architecture](architecture.md#the-player-on-the-clock)); the other
aircraft, the ground units and the ships are drawn from the finer state
too ([architecture](architecture.md#the-other-actors-on-the-clock)); and
after the flight (the won view, a crash, the landing) the aircraft and
the camera are placed ahead of their last pose, at the logic's time, not
between the last two; in the replays and the demo each frame is placed
toward the next recorded frame, read ahead, at the logic's time too
([architecture](architecture.md#the-replays-and-the-demo)); and the
gun's lead mark keeps its ring by the game's steps, not the frames drawn
([architecture](architecture.md#the-aim)). What is said below holds for
the console's logic. This is how the port
draws the flight at the display's rate (60, 120, 144 Hz or more) while the
game keeps its own.

## Where the game is

The flight runs at 30 frames a second: `flt_run` calls `flt_frame` in a
loop, and `flt_frame` (Bellissima's `src/dat00/flt_main.c`):

1. updates the world, unless paused: object distances, `flt_update` (the
   player, the other objects, the missions' scripts), the replay's record,
   the map's texture scroll (`map_scroll_x`, `map_scroll_z`), the frame
   counters;
2. draws it, `flt_draw`: the camera (`cam_follow`), the sky, the map, the
   objects (`obj_draw_all`), the HUD (`hud_frame`), the fade and the pause
   menu, into the ordering tables of the frame being built;
3. waits two vertical blanks since the last wait (`VSync(2)`), shows the
   frame (`PutDispEnv`), sends the ordering tables to the GPU, and swaps
   and clears the buffers.

Updating and drawing are already apart. The game draws exactly one frame
per update, so on the host each frame is shown twice at 60 Hz, four times
at 120.

## The approach: draw between the game's frames

The game's logic stays at 30 a second, as it is: its physics, its scripts
and its timings are tuned to it, and a matching decomp keeps them so.
Between two updates the port draws extra frames, each with the world placed
between the last update and the one before, by the time that has passed
(the usual interpolation: the picture is one update, 33 ms, behind the
logic, and never shows a place the logic did not reach).

The port replaces `flt_frame` (`src/game/replace/`, [architecture](architecture.md#replacing-game-code)):

- after each update it keeps each thing's pose: the camera (`cam_obj`), the
  player (`plr_actor`) and every live object of `obj_table`, their position,
  rotation and matrix, and the map's scroll;
- for each frame the display asks for, it writes the poses between the last
  two into those objects, rebuilds their matrices from them as the game
  does, runs the draw (step 2) and shows the frame, then puts the newest
  poses back, so the next update starts from exactly what the game left;
- the update's clock is the port's (`src/game/frame.c`): while the flight
  draws at the display's rate the game's `VSync(2)` does not wait, the
  window's swap waits for the display, and an update is due each 30th of a
  second; the port draws as many frames as the display shows until then.

An object is placed between two poses only when it was the same object at
both: alive in that slot in both updates, of the same kind, and not further
apart than it can fly in one update. A missile fired this update, an object
that took a slot another left, or the camera cutting to a new view, is drawn
where it is now. Angles go the short way round.

## The order of the work

What steps 1 and 2 found: drawing changes two things the game reads
later. `flt_draw` runs the camera (`cam_follow`), and the radar's jamming
noise draws from the BIOS's random numbers, which the game's logic draws
from too (paused, it seeds them again each frame). Everything else a frame
writes the next builds again: packets, ordering tables, the packet
pointers. A frame between is therefore the game's frame drawn as when
paused, without the pause's menu, the camera left where the update put it
and the random numbers put back (`--trace-draw` and `tools/drawtrace.py`
show what a frame changes, [releases](release.md)).

What step 3 found: the camera moves as the game draws (`flt_draw` calls
`cam_follow` first), so the port's `flt_draw` runs it itself for an
update's frame, keeps the poses, places them, and has the game's own call
leave the camera so. The look back turns the view half round in one
update, as a cut: a turn of more than a quarter between two updates is
drawn as one. Behind the aircraft the game draws the player in the
camera's own space, so there the camera's pose alone moves the world; the
player's placed pose shows in the other views, and with `model=replay`.

What step 4 found: the HUD (`hud_frame`) runs as the game draws, and works
out some of what the game reads: the player's targeting record (its
target's grade, the bearing to it), how far the target is from the sight
on the screen (which the player's flight reads), the map's turn. It does
so while paused too. So the HUD of an update's frame runs with the newest
poses, put there for it, and a frame between puts those back after it. A
shot is the same between two updates when its slot is in use at both and
it is a 30th older; another aircraft, when its slot holds the same model,
drawn, at both. In a 42-second fight in mission 1, 98% of the things drawn
were placed between.

What step 5 found: the HUD of an update's frame, run with the newest poses
for the game's sake, drew its boxes, ladder and radar one update ahead of
the world, then the frames between drew them behind again: a box went
forward, back and forward each update. `hud_update_readouts` works out,
from the pose the HUD is given, both what the game reads (the height above
the ground, for its warning) and what is only drawn (the heading, pitch and
roll of the ladder and tapes, the altitude's readout, the radar's turn).
So the HUD still runs with the newest poses, and the drawings that show the
poses put the frame's back while they draw: the target boxes (as the
look's turned view already re-placed them), the radar, the map, and the
readouts only drawn, worked out again from the frame's pose. Text, numbers
and blinking stay on the game's frames.

What the first playtest at 120 Hz found:

- **Behind the aircraft with the view turned** (the right stick), the
  aircraft and the HUD jumped to the unturned view on every frame between.
  The look turns the view after the game's camera and says so for the
  update's frame only (`alphaville_cam_turned`, which the HUD clears); the
  frames between drew as if it were not turned. The poses now keep it, and
  a frame between turns as its update did.
- **The sky flickered**, a pixel up or down. The game draws it flat, from
  the camera's pitch, height, heading and roll, each rounded to the
  console's pixels (`sky_draw`), and the frames between moved it in whole
  steps, unevenly. Its corners are worked out again without the rounding,
  from the angles placed between with their fractions, and given to
  PsyCross's sub-pixel table, still flat ([architecture](architecture.md)).
  The storms' flash and thunder timers (`sky_flash_timer`,
  `sky_thunder_timer`) count frames drawn, so the frames between put them
  back.
- **The radio hurried and the tones repeated.** `hud_phase_events` counts
  the holds of a message's and an alarm's priority and the wait for an
  alarm's second sound once a frame drawn, paused or not, and does what
  is at a step of the phase again on each frame the count stands; the HUD
  starts its seeker's and warning tones when a timer that stands in a
  frame between is at a count. A frame between now shows the first counts
  nothing is at and holds that do not run, and starts no sound
  ([architecture](architecture.md#what-the-clock-runs)).
- **The ground jiggled.** `map_draw` places the cells from the camera's
  place rounded to their units, a step of up to a pixel, and bends each by
  the earth's curve at its middle, so two cells place a corner they share a
  fraction of a pixel apart and the corner flips between them. The cells'
  and the buildings' places are worked out again without the rounding, and
  each cell's corners bent by their own places
  ([architecture](architecture.md)).

`tools/motion.py` measures how evenly each kind of polygon moves in a
`--trace-motion` trace ([releases](release.md)): in a turn, nine in ten of
the ground's corners went from bending up to 0.37 of a pixel from frame to
frame to 0.12, and the sky's from 0.37 to 0.09.

What the second playtest found, less often:

- **The sky glitched and the buildings' textures jittered.** Where two
  things' vertices fell on the same whole pixel in a frame, PsyCross's
  sub-pixel table kept one for both: a corner of the sky, placed flat, gave
  way to the ground's vertex beside it, and a building's base corner took
  the ground's, each up to a pixel off and its texture leaning with the
  other's depth, for that frame. The trace showed 30 of the sky's corners
  and 204 of the buildings' so drawn in an eight-second turn. The table now
  keeps each thing's vertex at a pixel, and each polygon takes its own
  thing's ([architecture](architecture.md)): none are, in the turn, the
  look or the combat flights, and nine in ten of the buildings' corners
  bend up to 0.06 of a pixel between the game's frames.

What step 6 found: the game plays a recording back a frame each update,
in the flight's frame for the replay after a mission (its phase `0x40`,
which loops until Start) and
in a frame of its own for the title's demo (`demo_frame` and `demo_draw`,
the counterparts of `flt_frame` and `flt_draw`): `demo_replay_load_frame`
writes the recorded frame into the player, the actors, the missiles and
the gun's rounds, and `demo_replay_camera` places the camera from the
player by one of four views. So the frames between are drawn as the
flight's, the demo's through the same code, and three things differ:

- **Cuts.** The recording's start and its loop (`demo_replay_clear`,
  which counts `demo_loops`), the flight's switch to the replay and back,
  and a change of the replay's view (`demo_replay_view`: the player
  presses L1 or R1, the demo's recording changes it) are cuts: the
  newest is drawn. Two updates are of one piece when both are the
  flight's, or both loaded frames of the recording one after the other.
- **Which thing is which.** The recording puts the things of a frame in
  the slots in the order recorded, only those near the player: one gone,
  those after it move up a slot. And it sets no shot's age, which tells
  a shot in the flight from the next in its slot. A thing of a recorded
  frame is found in the frame before by where it was: an actor of the same
  model or a missile, the nearest within some seven times what an
  aircraft flies in an update and turned by less than a quarter turn; a
  gun round, the nearest behind it on its own line (a round flies
  straight, and a stream's rounds share the line). With the flight's
  rule, the slot's, 6124 things of a 20-second replay were placed between
  and 1128 drawn where they are (the anti-aircraft fire's rounds); with
  these, 7180 and 72.
- **What the demo's drawing changes.** Its frame between is the demo's
  frame as when paused (`sys_paused`, which `demo_frame` heeds), with the
  random numbers, the storms' timers, and the count of buttons toward the
  flight's credits (`demo_input_seq`, which `demo_draw` steps from the
  buttons pressed this update) put back.

The replay's camera circles the player close by, which showed what the
flight's distant aircraft hid: `obj_draw_all` places each missile and
actor from its place less the camera's shifted down by 12 bits, turned and
rounded again, and every vertex of the model moves by those roundings, a
different fraction each frame: the aircraft shook by up to half a pixel,
at the game's rate as at the display's. Each model it draws is now given
its translation without the roundings for the sub-pixel projections, as
the ground's cells are ([architecture](architecture.md)). In the replay's
circling view nine in ten of the aircraft's corners bent up to 0.56 of a
pixel; now 0.06 (0.09 at the updates' frames), the ground's 0.06 and the
sky's 0.00; in the demo, nine in ten of the models' corners from 1.14
between the updates to 0.12.

### The HUD and the look

What the 0.6 playtest found, on a 240 Hz display with
`framerate=deltatime`: the flight smooth, but the HUD
jittering while the view turned, by the look (the right stick) or the
target view (△ held), as if it were drawn at a lower rate. Flown under
`--fast` at 240, 144 and 120 a second (`--logic-dt 1/8`, `5/24`, `1/4`;
`tests/scripts/hud-look.txt`, `--log drawn`), four things were found:

- **The HUD's middle moved by whole pixels**, from the game step's
  cameras. While the view is turned, the middle (the ladder, the tapes,
  the sights) is moved to where the view shows the way the game's camera
  looks ([architecture](architecture.md#input)). That was worked out to
  the whole pixel, and in a game step's frame from the game step's
  cameras, the HUD running there with the newest poses: as the view
  turned, the middle went on by a pixel on some frames and by two on
  others. Of the frames it moved in, nine in ten were half a pixel off the
  line through the frames before and after (a whole pixel at the game
  steps' frames at 144). It is now the turn the frame's world is drawn
  with, the cameras' rotations in floating point, moved by the whole
  pixels and drawn the part of a pixel further (`PsyX_Nudge_Add`): nine
  in ten within 0.15 of a pixel of the line at every rate, at the game
  steps' frames as between.
- **The free look's turn was whole units** in the meshes' camera in
  floating point: as the look slowed toward the stick's, the view, the
  world and the middle with it, went on by a unit (a pixel and a half) on
  some frames and none on others. The look's turn keeps the fraction the
  logic's steps bring it to.
- **The target view was made of whole angles**: the direction to the
  target (`vec_local_angles`), rolled and blended in whole numbers, and
  the meshes' camera took its matrix. As the aircraft flew, the view went
  on by a unit (0.6 of a pixel) every few frames, the world with it. The
  meshes' camera is now given the same view in floating point (`fx_spawn.c`);
  in the target view at 240 nine in ten of the ground's corners bent up to
  0.30 of a pixel from the line through the frames before and after, now
  0.01 (0.02 at the game steps' frames).
- **The ladder's, the tapes' and the radar's angles by two rules.** A game
  step's frame at its whole time draws the player's record itself, whose
  angles the game reads from its matrix, cut toward zero; the frames
  between are given the logic's, each to the nearest unit. The two differ
  by up to a unit for the same attitude, so the ladder, the heading and
  the roll went a unit off and back at 88% of the game steps' frames at
  120 and 240 a second (16% at 144), the ladder's lines a pixel at times.
  The HUD's angles now follow one rule in every frame, the logic's to the
  nearest unit (`alphaville_player_hud_angles`): none.

The retest after that, in a 16:9 window with `hud=center`: the middle
steady while the view turned, the parts toward the edges still
jiggling. A development build's `--log hud` prints each HUD packet's name
and place in every frame drawn, with its part of a pixel; in the same
flight at 240, of the frames the view was turned in:

- **The corners went on with the middle.** The fuel, the damage, the
  missiles, the time and the radar keep their place while the view turns
  (their anchors, [architecture](architecture.md#widescreen)), but the
  middle's part of a pixel was given to every packet the HUD drew: they
  went on by it and back a pixel each time the middle's move reached the
  next whole pixel, nine in ten 0.5 of a pixel off the line through the
  frames before and after. Now an anchored packet keeps its whole pixels,
  in a moved set or not (`PsyX_Moved_Begin` takes the move with its part):
  none off them.
- **The tapes' clipping areas moved by whole pixels**, the tapes they cut
  by the part too: their edges half a pixel off the line in nine frames
  in ten. A moved set's drawing areas now move with its part, the
  clipping rectangle worked out in the window's pixels from it: 0.06.
- **The ladder and the tapes were placed at whole pixels** by their angles
  and readouts: the rungs by the pitch, turned by the roll a corner at a
  time, the tapes scrolled by the heading, the altitude and the speed.
  Their ends went on by a pixel now and then as the aircraft turned,
  apart from the middle's even move: 0.3 to 0.6 of a pixel off the line.
  Each corner and each number is now drawn where the game's own rule puts
  it from the frame's angles with their fractions and the readouts
  undivided (`PsyX_Nudge_Corner`): 0.06, and the readouts' digits and the
  rungs' numbers as the game has them.
- **The arrow toward a target and the ring's pointer** were turned by
  whole angles at whole pixels, and in a game step's frame from the newest
  poses: the arrow up to two pixels off and back at the game steps'
  frames, the pointer one. Both are now turned in floating point from the
  frame's poses, the arrow by the target's direction in the camera, as
  the boxes are: nine in ten within 0.02 of a pixel of the line, the
  pointer 0.06.
- **The gun's lead mark** (mission 5, a target ahead) was projected from
  the aircraft's whole place and angles, in the game's units of 2048, to
  the whole pixel: half a pixel off the line in the frames between, a
  pixel at the game steps' frames. It is now drawn where the same
  projection in floating point puts it, from the aircraft's place and
  attitude with their fractions: 0.01 between, 0.13 at the game steps'
  frames. Where the round's flight to the target changes by a game step
  the game reads another entry of its ring and the mark jumps, as on the
  console; while the target draws away that is most game steps.

Text and numbers stay on the game's steps; their places follow the frame.
The `hud-look` tests check the middle, the corners, the tapes, the ladder,
the arrow, the pointer and the gunsight, the angles and the game's state, with
`hud=center` at 120, 144 and 240 and `hud=edges` at 240
([testing](testing.md)), and `motion-look` the world in the target view.

1. **Find what drawing changes.** Drawing a frame twice must not change the
   game. Trace every address `flt_draw` and what it calls write during an
   update, on the console and in the port, and sort them: what the draw
   builds and throws away (packets, ordering tables, the scratchpad it saves
   and loads), which may run any number of times; and state the logic reads
   later, which must not. `cam_follow` (the camera's smoothing) and
   `hud_frame` (its flags and alerts) are the first to read. Each piece of
   state is either moved into the update, kept and put back around the extra
   draws, or found harmless.
2. **Draw more frames, unmoved.** The replaced `flt_frame` draws every frame
   the display asks for, each from the newest poses. Nothing moves yet, so
   the picture is as now; this step proves the drawing repeats cleanly: the
   packet buffers reset per draw, the double-buffered tables, the fade, the
   pause menu, and that every test passes.
3. **The camera and the player.** Most of what the eye follows: the world
   turning around the camera, and the player's plane in the third-person
   views.
4. **Every object**, by its slot, with the same-object check above; then the
   map's scroll.
5. **The HUD.** What is projected (target boxes, the pitch ladder, the
   radar's sweep) follows the poses the frame was drawn with; text, numbers
   and blinking stay on the game's frames.
6. **The demo and replays**, which play recorded poses: placed between them
   the same way. Done (above).

The title's and the briefings' screens update and draw 60 times a second
(Bellissima's `sys_vsync_mode` 0, a wait of one vertical blank); their
pictures are wide with `widescreen` ([architecture](architecture.md#widescreen)).
With `framerate=console` a display of 60 a second shows each frame once and
a faster one shows each more than once. With `framerate=interpolation` the frames
between theirs are drawn too: the hangar's model and its camera, the
briefing map's scroll and markers, the cursors, the panels that slide, the
fades and the title's sky move at the display's rate, while the game's
logic keeps its 60 steps.

The menus are dozens of screens, and each builds its packets as it
updates, with no drawing of its own to run again at another time; so
rather than a replacement for each, PsyCross draws each of their frames
again from its primitives (`PsyX_Between_*`). Each scene is kept as drawn,
and each primitive is found in the scene before:

- one drawn where another was, with the same corners, stays there,
  whatever it is: a letter of a menu's entry that changes colour as the
  highlight moves is not taken for the same letter of the entry before,
  which would slide across;
- the others by what they are: their kind, their texture and their place
  among those of their kind in the display list, a few left out where the
  two lists differ, or the nearest to where it was going when the lists
  differ more; not further than 96 pixels, of the same shape, not a jump
  (a thing that stood still and is suddenly elsewhere is drawn there), and
  only where its corners agree with its neighbours': a face of a model
  taken for another one at its corners, as the hangar's aircraft turns and
  its faces are sorted anew, is refused;
- a polygon of the 3D not found takes its corners' places in the scene
  before from the polygons found that share them, so that a model's faces
  move together and meet in every frame between.

The scene is drawn again from what the screen held as it began, each
primitive found placed between where it was and where it is, its colour
too; one not found (a new one, a text changed) is drawn where it is, as
the newer scene has it. A scene with fewer than a quarter of its
primitives found or kept in place is a cut, drawn as it is, and so is the
first of each screen (a change of the game's `sys_mode`: the title's
demo, the briefings' parts). The update's own frame is drawn at the scene
before's places and the frames between follow, as in the flight; the
frame the game reads back is the one it drew. In the campaign's start, 99
in 100 of the menus' primitives are found or kept in place. A development build's
`menus-rate` tests check it ([testing](testing.md)): the same screens and
results as `framerate=console`, every scene drawn again, each change of
screen a cut, in the hangar the corners drawn between bend by under a
hundredth of a pixel, the updates' by half the console's, every primitive
at the same place in two updates there in the frames between, and the
primitives meeting where the updates' do; in the title's OPTION menu the
same as its highlight moves.

The menus' models, the hangar's aircraft (and the dark ones beside it)
and KEY CONFIG's controller, are the game's own polygons, projected by the
GTE and sorted far to near by their faces' middles, to a sixteenth of the
GTE's depth units. Two faces that overlap, nearly as far, change places in
that order from one update to the next as the model turns, and the farther
was drawn over the nearer, then under it again: the model flickered
through itself. The console does the same; at 240 frames a second each
order held for the four frames of its update. With `depthbuffer=on` and
`vertices=native` each of their polygons is drawn by its depths
(`PsyX_Depth_Add`): each corner at the depth the GTE projected it at,
tested per pixel among the model's faces, the later of two faces in one
plane in front, as the model viewer's meshes are. They stay the game's
packets, so the frames between draw them too; the hangar's room and props
keep the game's order. Counted on a grid of points over the model (a face
on top at a point in one update, another in the next and the first again
in the one after, all three updates covering both faces): in 169 updates
of KEY CONFIG's controller tilting at 240, 33 such fights in the game's
order and none by depths; in 226 of the hangar's aircraft changed and
turning, 93 and none. At the console's rate the game's order fights as
often (85 in 171 updates of the controller and 439 in 276 of the hangar,
counted at every point the faces cover; none with depths). The
`menus-models-hangar` and `menus-models-keycfg` tests check it against
`depthbuffer=off` ([testing](testing.md)).

The movies play at their own rate.

## The setting

`framerate=console` keeps one frame per update, as the console: in the
menus each of the game's 60 a second shown once, paced by the game's wait
for the vertical blank; `framerate=interpolation` (the default once playtests
agree) draws at the display's rate. Changed in the menus, either takes
effect at the next frame; in the flight, at the game's next step. Interpolation
needs no other setting: with `vertices=console` the frames in between still
draw at whole pixels.

`framerate=deltatime` (0.6, [roadmap](roadmap.md)) goes further: the logic is
stepped once a frame, by the time the frame took, and nothing is drawn a
game step behind. How a display's timing is taken
([architecture](architecture.md#the-displays-own-steps)):

| What the display does | The step |
|---|---|
| a frame on time, with vertical sync (60, 120, 144, 165 a second...) | 30 over the rate, exactly: 1/2, 1/4, 5/24, 2/11 of a game step |
| a frame late or early by more than a tenth (a display whose rate varies, a busy host) | its time, to 1/1920 of the display's frame |
| frames dropped, two or three of the display's | their time |
| a hitch longer than a 30th of a second, up to four | a game step: the game slows, never running steps to catch up |
| a wait of more than four 30ths (the window moved or dragged) | one frame of the display's |
| vertical sync off, the frame limiter off | each frame held to 2 ms, then its time |
| the window dragged to a display of another rate | the next frame's at the new rate, the clock's fraction kept |
| paused, or the settings menu open | steps as usual: the counts stand while paused, the game is given nothing while the menu is open |

A display slower than 30 a second, or a computer that cannot draw 30
frames a second, plays the game slower, as `framerate=console` does. The
shortest step is a 32nd of a game step: on a display faster than 960 a
second the game would run fast.

On the web the browser shows a frame when the page gives it back: each
frame waits for the browser's next animation frame, and the display's
rate, which the browser does not tell, is taken as 60, each frame's time
measured. The `displays` tests and `tools/displays.py` play these
displays under `--fast` against the console's logic
([testing](testing.md#every-display)).

### What differs from the console's logic

By design: a change of the controls within a game step is taken for the
time it was held, so the game's state is its own from there (the aircraft
within the `player` tests' bounds); the replay records that game. What
stays on the game's steps (the other actors' decisions, periods and
countdowns, collisions, a hit's kick on the player's aircraft, the HUD's
text and numbers) is drawn at the logic's time but changes 30 times a
second.

The settings: `model=replay` draws the player's aircraft from the logic
too, as the other views do; a change of `framerate` from the
menu waits for a whole game step (at most a 30th of a second); the
settings menu and the pause leave the steps going.

Slow computers: below 30 frames a second the game slows, as with the
console's logic; the shortest step is a 32nd of a game step (960 a
second).

### Known gaps

With steps of 5/24 a target box in a game step's frame drawn past its
whole time can be up to 0.4 pixels behind where the console's frames place
it, a fifth of its move in the step (mission 3 near the screen's top
corner, as if from the frame before's camera); for a target passing within
two game steps of the gun's rounds (missions 13 and 28) the box sweeps
along the projection's curve, up to 17 pixels from the line between the
console's two frames, which the `aim` tests' bounds do not allow for.

With `vertices=console` the HUD's lines and digits are drawn at whole
pixels from its middle, as the game draws them: the ladder turning with
the roll and the tapes scrolling step by a pixel. The radar's contacts
step by the radar's pixels, its cells, as on the console. The seeker's
circle goes toward its target in the game's steps (the lock's time is
counted in them). Where the controls
change at a game step (the tests' `--pad-steps`), the look's turn changes
its pace at that game step's frame.

## Tests

By logs and rules, as the rest ([testing](testing.md)):

- **The game is unchanged.** A development build logs a digest of the
  game's state at each update (the player's pose, the objects' table, the
  random seed). Over a mission, `framerate=interpolation` with a fixed number of
  draws per update under `--fast` must log the same digests as
  `framerate=console`; and every campaign and mission test passes with it
  on.
- **Frames are drawn between.** Over a flight, a count of frames drawn per
  update, and of objects placed between poses against those drawn where
  they are (as the `subpixel` test counts its polygons); and over the
  replay after a mission and the title's demo, the camera, the player and
  another actor placed a share of the way between the recorded frames on
  each frame between, the replay's own state unchanged (the `hfr-replay`
  and `hfr-demo` tests).
- **The motion is even.** A log of the camera's pose per frame drawn: while
  it turns, no frame repeats the last one's pose, and the steps between
  frames vary no more than the logic's own between updates. A trace of
  every polygon's corners on the screen: the sky's and the ground's move
  evenly between the console's pixels (the `motion` test), and in the
  replay the aircraft's too (`motion-replay`).

A playtest decides the rest; what it finds becomes a rule here.

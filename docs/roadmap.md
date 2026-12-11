# Roadmap

What each release holds, done and to do. An item becomes an issue when its
work starts. Enhancements are settings, sorted [by kind](#enhancement-kinds).

## 0.1: the game runs (released 2026-12-07)

- Bellissima's C compiled for the host against PsyCross; the three retail
  programs linked into one executable ([architecture](architecture.md)).
- The player's disc image read directly (`.bin`/`.cue`, `.iso`, `.chd`):
  files, streamed music, movies.
- Drawing, geometry, sound, input (keyboard and any game controller, with
  rumble, analog throttle and yaw on the right stick) and saves, native.
- Windows, Linux and web builds; macOS and 64-bit hosts from source.
- Checked: all 30 missions and the whole campaign, unattended, on macOS
  ([the campaign](release.md#the-campaign-checked)); release builds in CI to
  their window, the web through every mission's start.

## 0.2: graphics (released 2026-12-08)

- Rendering at the window's resolution, up to 1,920 lines inside (4K and 8K
  are scaled up from that).
- Sub-pixel vertices and textures in perspective: no wobble, no sliding
  textures (`vertices=console`, `textures=console` for the console's).
- Widescreen at any shape, 32:9 and past (`widescreen=off` for 4:3);
  `hud=edges` puts the HUD's corners in the window's.
- Tall windows filled: the 4:3 width kept, more shown above and below.
- Settings in `alphaville.cfg` ([settings](settings.md)).
- Sanitizers (AddressSanitizer, UndefinedBehaviorSanitizer) over every
  mission and the campaign; CI's checks under both ([testing](testing.md)).

## 0.3: controls (released 2026-12-08)

- **Presets** in `controls.cfg`: modern (new files), original, and
  original+camera ([controls](controls.md)).
- **Look around with the right stick**, from the cockpit and behind the
  aircraft; **R3 looks back**, **L3 changes the view**. In modern the
  throttle is on the triggers and the rudder on the shoulder buttons.
- **Hold △ for the target view**; a tap still picks the next target.
- **Analog throttle** at the pull's share of the aircraft's own rate.
- **The aircraft's model behind it** a setting: the game's own, or the
  whole model the replays use (`model=replay`).
- **Every action remappable**, the port's new ones (the look, look back)
  included; the hold time too.
- A development build's script plays a game controller of its own, and logs
  the game's state and the camera: the `look` test checks that the game
  plays the same with the look as without ([testing](testing.md)).

## 0.4: high refresh rate (released 2026-12-10)

- **`framerate=display`**: the flight drawn at the display's rate (60, 120,
  144 a second or more) between the game's frames, its logic at its own 30
  ([plan](refresh-rate.md)). The camera, the aircraft, the missiles, the
  gun's rounds, the ground's scroll, the sky and the HUD's target boxes,
  pitch ladder, tapes and radar move between them.
- The ground, the buildings and the sky placed without the game's rounding
  to pixels, so they hold still at any rate.
- A motion trace of what is drawn, frame by frame (`trace=on` and F9, or
  `--trace-motion`), and `tools/motion.py`, which finds what moves
  unevenly ([settings](settings.md)).

## 0.5: native 3D

- **The world's meshes drawn as a modern game draws them** ([plan](native-3d.md)):
  the ground, the buildings and the models handed to the GPU in 3D, with
  its clipping and textures in perspective, in the game's own order. No
  more textures that readjust as the ground comes closer (the game's cuts
  of near cells), no polygons lost near the camera. Done
  (`vertices=native`, the default): the ground, the buildings, the models
  (the aircraft, the missiles and the ground targets) and the effects (the
  gun's rounds, smoke, explosions, exhausts, rain, stars, debris), with
  the HUD's target boxes following their targets between pixels.
- The demo and the replays drawn between their recorded poses, and the
  aircraft and missiles placed without the game's rounding to pixels, so
  the replay's close views hold them still (done: [plan](refresh-rate.md)).

What else in the drawing is there for the console's sake, to be done
natively once the meshes are (each a setting, [by kind](#enhancement-kinds)):

- **A depth buffer** for the meshes (Graphics): what the game's
  ordering tables sort wrongly, where two things overlap, drawn by depth;
  the game's order kept for what lies flat on something else (markings on
  the ground). Done, on by default: `depth=on`
  ([native 3D](native-3d.md#far-textures-and-depths-done)).
- **Shading per pixel**: where the game shades per vertex (the sun's
  light on the models, the fog toward the horizon), the same formulas
  worked out per pixel. Needed as much as wanted: the game's cuts of near
  polygons also made its shading finer, and the meshes are drawn uncut.
  Done, on by default: `shading=pixel`
  ([native 3D](native-3d.md#shading-per-pixel-done)). The game's light is
  the sun's on the player's aircraft seen from behind, and its fog the
  ground's and the buildings' palettes faded by the face; both are per
  pixel now.
- **Smooth edges** (Graphics): the polygons' edges anti-aliased
  (multisampling), which the console could not do. Done as a setting,
  `edges=smooth`, four samples a pixel, the default since the render
  target is the window's size (below).
- **Texture filtering** (Graphics, off: it changes the look): textures
  filtered after their palettes are looked up. Done as a setting,
  `filtering=smooth`, for the meshes, each polygon within its own part of
  the texture. The far ground does not shimmer either: `far=smooth`, on
  by default, averages a texture where it is drawn smaller than it is
  ([native 3D](native-3d.md#far-textures-and-depths-done)), filtered too
  with `filtering=smooth`, so that it moves smoothly
  ([native 3D](native-3d.md#the-picture-finished)).
- **The HUD's lines at the window's resolution** (Graphics): the pitch
  ladder, the boxes and the radar drawn as thin lines, not as the
  console's pixels scaled up. Done, the default: `lines=thin`.
- **The 2D sharp at every window size** (Graphics): in a window that is
  not a whole number of times the console's 320x240 (1920x1080 is four
  and a half), the HUD's and the menus' texels all the same width, the
  pixels between two blended, where the nearest texel made them four
  pixels wide and five by turns and the text uneven. Done, the default:
  `sprites=sharp` ([native 3D](native-3d.md#the-2d-sharp-at-every-window-size));
  at a whole scale it is the same picture as before.
- **The render target the window's size**: the 3D drawn at the window's
  pixels one for one, not at a whole scale of all of VRAM and shown
  smaller, so that a frame costs what the window's pixels do. Done
  ([what a frame costs](native-3d.md#frame-cost)); it is also native 4K
  and more, as large as the GPU's largest texture.
- **Dithering** (Graphics): the console's pattern on shaded polygons, made
  to hide its 15-bit colours. Done as a setting: `dither=off` draws them
  plain; the pattern stays the default, as every release has drawn it.

Also done for the meshes: **the camera in floating point**, its rotation
made of what the game makes its camera of and not of the game's matrix in
4096ths, so that the scene moves evenly between the game's frames
([plan](native-3d.md#the-camera-done)).

Each comes with its measure in the trace or the state logs, and the tests
and tools (`tools/motion.py`, the trace's records) follow the meshes.

- **Settings changed during play** (Quality of life): every setting changed
  by a key of the number row, with a note of its new value, or in a
  settings menu (F1, or a controller's guide button) over the game, drawn
  with Dear ImGui and grouped by enhancement kind, each in effect at the
  next frame and saved. Done ([settings](settings.md#changed-during-play)).

## 0.6: delta time

- **Logic at the display's rate**: the flight's per-frame quantities
  (speeds, timers, smoothing, chances per frame) named in Bellissima and
  made functions of the time step, one system at a time behind a setting.
  Kept exact at 30 Hz (the same state digests as the console's logic over
  every mission) and checked against the 30 Hz game at other rates. The
  tools and lessons go to Stagecoach for other ports.
- **Finer state**: positions, speeds and timers kept in the console's
  fixed-point units lose their fractions when stepped 144 times a second
  instead of 30; they are kept in finer units, the 30 Hz digests still the
  console's.
- **Input each frame drawn**: with the logic at the display's rate, the
  picture is no longer an update behind (0.4's interpolation) and the
  controls are read for each frame, not each 30th of a second.
- **The tests at any rate**: the state logs and the campaign's checks run
  at 30, 60 and 144 Hz, with what may differ (and by how much) named.

Done so far: the clock and the harness ([architecture](architecture.md#the-clock)).
`logic=display` steps the logic by a clock that keeps the fraction of a
game step beside the game's step counts, with the tests a step asks of
them; the game's own step, everything not yet converted, runs each time
the clock completes one. With steps of 1 every mission's flight and the
campaign are the console's, state for state, and with steps of a half,
5/24 (144 a second) and 3/2 too, the clock's times within a 30th of a
second of the console's (the `logic` tests, [testing](testing.md)). The first
systems are on the clock ([what the clock runs](architecture.md#what-the-clock-runs)):
the player's track for the debriefing, logged in the logic step that
holds its time; and the radio's times and the HUD's tones, which the
frames between no longer repeat or hurry (the `events` tests). The first
amounts per step ([architecture](architecture.md#amounts-per-step)): the
gun's rounds, the missiles, the debris, the smoke and the explosions move
in each logic step by its share of their amounts, in finer units kept
beside the game's records, with their ages; they arrive at every game
step exactly where the game's own step puts them, and the frames are
drawn from that state, so the debris, the smoke and the explosions move
with the display too, in the replays as well (the `fine` tests). The
player's aircraft and the controls
([architecture](architecture.md#the-player-on-the-clock)): the controls
are read for every logic step, and each takes its share of what the
game's own step gives with them, so the aircraft's speed, turn and place,
and the camera that follows it, move in every frame from the logic, at
the logic's time, not a game step behind; a push of the stick shows 12
ms later at 144 a second, against 54 at 30. With the same controls all
through a game step the step is the game's own, bit for bit; a change
within one is taken for the time it was held, and the aircraft stays
within stated bounds of the console's logic's (the `player` tests).
The other aircraft, the ground units and the ships
([architecture](architecture.md#the-other-actors-on-the-clock)): they
decide on the game's steps and move in each logic step by its share,
arriving where the game's step puts them (an aircraft's place exactly,
the attitude within a few angle units, given back over the next step),
so a missile reaching its target and the gun's lead line up in every
frame. The views after a flight, a crash and the landing are drawn at
the logic's time, the camera and the aircraft placed ahead of their last
pose, with no step back from the flight to them (the `others` tests, at
steps of 1, a half, 5/24 and a quarter). The periods and countdowns that
steer the other aircraft (`PERFRAME(every)`, `PERFRAME(timer)`) stay on
the game's steps, for the reasons in
[architecture](architecture.md#the-other-actors-on-the-clock): what they
decide is drawn at the logic's time. The replays and the title's demo
are drawn at the logic's time, each frame placed toward the next
recorded frame read ahead ([architecture](architecture.md#the-replays-and-the-demo),
the `replay` tests). The HUD's lock and the gun's lead mark no longer
run with the frames drawn: the lock is the console's, and the mark at
every whole time the console's to the pixel (it was up to 1251 pixels
off at 144 a second), between them within 2 pixels of where the
console's frames place it, a missile closing in on its target as at the
game's steps ([architecture](architecture.md#the-aim), the `aim` tests).
Every mission's first 16 seconds pass at steps of 1, a half, 5/24 and a
quarter, the same game state for state and every frame within the
bounds above (`tools/rates.py`, the `rates` tests, the table in
[testing](testing.md#every-mission-at-every-rate)). The campaign plays
the same at every rate: with steps of 1, a half, 5/24 and a jittered
display's, the same 23 missions to the ending and a new campaign and the
same results of each (the mission's time, the hit points, the money, the
points, the records; one place of the debriefing's track a cell off, as
the track is logged at its time: the `campaign-logic` tests). The display's own timing
([architecture](architecture.md#the-displays-own-steps)): each logic step
as long as the display's last frame, frames on time taken as exactly one
of the display's, a late frame up to a game step (the game slows, never
runs steps to catch up), the window moved or dragged to another display,
vertical sync off; each of the game's steps in a call of its own, as the
game reads the controls once a call (the `logic-display` tests, with a
development build's frame times: `--logic-dt display:...`). The aim's
last gaps: a target box no longer drops to its whole pixel in the frames
between (1.9 pixels off before, within a tenth now), and a missile whose
step hits is drawn closing in to meet the explosion, not flying past its
target for the rest of the step.

**Before `logic=display` is the default** (for the user to decide after
a playtest; `framerate=display` with it, as `logic=display` draws a frame
for each step whatever `framerate` says):

- What the machine checked (development build, `--fast`, against the
  console's logic; [testing](testing.md#every-display)): displays of
  60, 75, 120, 144, 165 and 240 a second, one whose rate varies from 48
  up to 144 and to 240, vertical sync off at 60 and 144, a rate changed
  from 144 to 60 and back, a computer drawing 20 to 29 frames a second,
  stalls of a tenth of a second to five seconds, and the jittered
  displays: the same game at every game step, no step run twice or
  skipped, the clock never back, the camera and the player's aircraft
  moving by their step's share from one frame to the next (the
  `displays` tests, `tools/displays.py`); the player's aircraft within
  bounds of the console's logic's with a display whose rate varies and
  with vertical sync off (`player-display-vrr`, `player-display-free`);
  the gun's lead mark, the target box and the missiles where the
  console's frames place them, with a hit's kick on the aircraft
  (`aim-kick`) and with missiles locked on and hitting in missions 5,
  30 and 31 (`aim-hits-N`, flown by `tools/steer.py`'s scripts; 25 and
  28 hit too with `tests/scripts/combat.txt`).
- The web build runs `logic=display`: each frame waits for the browser's
  next animation frame (before, a paced frame never gave the page back
  and the browser stopped drawing), the display's rate taken as 60 and
  each frame's time measured: in a browser's window frames of 8 to 17
  ms, the page answering. A headless browser draws no animation frames
  to a paced page, so the web build is in the playtest.
- **The playtest**, short, each with `logic=display` and
  `framerate=display`, then once with `logic=console` to compare:
  1. Mission 1 at the display's own rate (60, 120, 144 or 165), vertical
     sync on: rolls, pulls, the look, the gun; the aircraft, the ground
     and the HUD move evenly, the controls answer sooner.
  2. The same with vertical sync off, and on a display whose rate varies
     (VRR, G-Sync, FreeSync) if there is one.
  3. The window dragged to a display of another rate, and held still
     by its title bar for a few seconds, mid-flight: the game picks up,
     no burst of steps.
  4. A mission with missiles at aircraft (4, 25): the lead mark, the
     target boxes and the missiles' trails, a missile meeting its
     target; and the player hit (the aircraft's jolt, as on the
     console).
  5. The pause and the settings menu mid-flight, `logic` changed there,
     and the replay after the mission with `model=replay`.
  6. The web build in a browser, mission 1 for a minute.
  7. A slow computer, or a busy one: below 30 frames a second the game
     slows as with the console's logic.
- What differs from the console's logic, by design: a change of the
  controls within a game step is taken for the time it was held, so the
  game's state is its own from there (the aircraft within the `player`
  tests' bounds); the replay records that game. What stays on the game's
  steps (the other actors' decisions, periods and countdowns, collisions,
  a hit's kick on the player's aircraft, the HUD's text and numbers) is
  drawn at the logic's time but changes 30 times a second.
- The settings: `model=replay` draws the player's aircraft from the
  logic too, as the other views do; a change of `logic` or `framerate`
  from the menu waits for a whole game step (at most a 30th of a
  second); the settings menu and the pause leave the steps going.
- Slow computers: below 30 frames a second the game slows, as with the
  console's logic; the shortest step is a 32nd of a game step (960 a
  second).
- Gaps known: with steps of 5/24 a target box in a game step's frame
  drawn past its whole time can be up to 0.4 pixels behind where the
  console's frames place it, a fifth of its move in the step (mission 3
  near the screen's top corner, as if from the frame before's camera);
  for a target passing within two game steps of the gun's rounds
  (missions 13 and 28) the box sweeps along the projection's curve, up
  to 17 pixels from the line between the console's two frames, which the
  `aim` tests' bounds do not allow for.
- The docs a player needs: the `logic` row of [settings](settings.md)
  and [refresh-rate](refresh-rate.md#the-setting) say what it does and
  what it changes; the players' README would name it with `framerate`.

## Later

- **Remastered aircraft models** (Graphics; a stretch goal): the player's
  aircraft complete from every side, with the moving controls and the
  sun's light of the game's model behind it, as `model=remastered`.
- **Draw distance** (Gameplay, off by default), done as `distance=far`
  and `farther` ([draw distance](draw-distance.md)): the ground, the
  map's objects, aircraft, ground units and effects two and four times as
  far out, the fog moved back with them, with `vertices=native`. The
  game's fixed tables of objects and effects needed nothing: they hold
  what exists, not what is drawn; and the meshes are not in its packet
  buffers. Left: the game's own polygons (`vertices=precise`) at the
  console's distance, and far models with more faces.
- **Sharper 2D** (Graphics): the HUD's, the text's and the menus' textures
  scaled up when they are loaded from the player's disc (a pixel-art
  scaler), and the movies scaled smoothly, rather than shown as the
  console's pixels made larger. (Their texels are already even at every
  window size: `sprites=sharp`, 0.5.)
- **Sound resampled as the console's sound chip does** (Sound): a sound's
  samples played at its pitch by the console's 4-point Gaussian
  interpolation and the music by its CD decoder's filter, from the
  hardware's public documentation, where 0.5 drew straight lines between
  samples; or better, a windowed sinc. Done: `resample=console`, the
  default, `sinc`, and `linear` for 0.5's ([settings](settings.md),
  [architecture](architecture.md#sound)).
- **Wingman orders in flight** (Gameplay).
- **Level select** and **model viewer** (Extras). Done
  ([extras](extras.md)): from the settings menu at the title's menu, any
  mission at any level in any of the 24 aircraft, flown at once or through
  the briefing, played as FREE MISSION where the save has reached it and
  otherwise leaving the save's progress as it was; and the game's own
  MODEL DISPLAY, whatever the save has opened, turned with the mouse and
  the look's stick or keys too. (The game's debug menu has no level select: its
  entries start the title, the briefing, the flight or the demo, and
  nothing in the retail program sets the buttons of its cursor, so it
  never opens.) The viewer's model is drawn as meshes
  (`vertices=native`), as the flight's are.
- **Android**, then other platforms.
- **The other releases** (Europe, France, Germany, Japan), which Bellissima
  builds from the same source.

Kept as the console's on purpose: the memory card's files (a save is the
card's file, as an emulator keeps it), the menus at their own pace, and the
game's order of drawing as the default.

## Enhancement kinds

Each is a setting ([settings](settings.md)), so the console's way is a line
away.

| Kind | What | Starts |
|---|---|---|
| Graphics | how the game is drawn, not what the player faces | on |
| Sound | how the game sounds, not what the player faces | on |
| Quality of life | controls and conveniences that leave what the player faces as it was | on |
| Fixes | the original game's own bugs, fixed (the port's own are simply fixed) | off |
| Gameplay | what the player faces or can do: anything that changes the balance | off |
| Extras | around the game: tools, viewers, menus to jump about | in their own menu |

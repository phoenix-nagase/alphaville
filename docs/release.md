# Releases and development builds

## What a player downloads

Each build CI makes is packaged by CPack
(`cmake/Package.cmake`) into `alphaville-<version>-<platform>`, an archive
with one folder:

| Platform | Archive | The program |
|---|---|---|
| Windows (`windows-x86`, `windows-x64`) | `.zip` | `alphaville.exe` and `SDL2.dll`, both on the static C runtime (no Visual C++ runtime to install); a window without a console. Beside them `alphaville.pdb`, from which a crash in the log is named by function ([the log](#the-log)) |
| Linux (`linux-x86`, `linux-x64`) | `.tar.gz` | `alphaville`, which takes SDL2 and OpenGL from the system; built on Ubuntu 22.04, so it needs glibc 2.35 or newer. Not stripped, so a crash's addresses in the log are found in it ([the log](#the-log)) |
| macOS (`macos-arm64`) | `.tar.gz` | `alphaville` for Apple silicon, which takes SDL2 from Homebrew; not signed. Made only when the build workflow is run by hand (Actions, build, Run workflow), which a release's tag does not do; it is attached to the release afterwards ([cutting a release](#cutting-a-release)) |
| Web (`web`) | `.zip` | `index.html`, `alphaville.js` and `alphaville.wasm`, to serve from a web server (browsers do not run it from `file://`); no particular headers needed |
| Android (`android`) | `alphaville-<version>-android-debug.apk` | the APK itself, not an archive, built by Gradle (the Android job), for `arm64-v8a` and `x86_64`, Android 8.0 (API 26) and newer; signed with the repository's own debug key, so it installs from a file manager or `adb install`, and over an older APK with the saves kept ([Android](android.md#packaging)). The disc image is chosen on the device ([Android](android.md)). No `README.txt` or `licenses/` beside it yet |

Beside the program in each: `LICENSE.txt` (Alphaville's), `README.txt`
(for players: the disc image, starting it on each platform, the controls,
where the settings and saves go; from `packaging/README.txt.in`) and
`licenses/`, the third-party licence texts: PsyCross, Dear ImGui, its
font (ProggyForever) and the list of kanji in its source (CC BY 4.0,
`imgui-kanji.txt`: compiled in though unused, and ImGui has no switch to
leave it out), libchdr and what it bundles (the LZMA SDK, miniz, zstd,
dr_flac), cgltf and the jsmn it carries, the Shinonome font (public
domain, `shinonome.txt`), SDL2 where it is in the package (Windows, the web), and on the
web Emscripten's runtime, musl, libc++ and libc++abi. Those the sources
carry come from the sources and the toolchain; `packaging/licenses/` has
the seven that live inside a source file or outside the bundled copy.

An AppImage for Linux is not made: the 32-bit program would need a 32-bit
AppImage runtime, and the system's SDL2 and OpenGL are what a desktop has
anyway. The macOS program is a plain executable, not an app bundle, and is
not signed or notarized, so macOS asks before the first start
(`packaging/README.txt.in` says how to allow it).

To make one locally, in a build folder: `cpack` (`cpack -C Release` with
Visual Studio); the archive is written to `package/`.

## The version

`-DALPHAVILLE_VERSION=0.1.0` sets it; without it, it is `git describe` of the
checkout at configure time (`0.1.0-3-gabc1234` past a tag, `dev-<commit>`
before any). `alphaville --version` prints it, the window's title shows it,
and the archives are named with it.

## The log

Every build writes `Alphaville.log` in the player's folder (the
[README](../README.md) lists it for each system; `src/platform/log.c`): the version
and the system at its top, the graphics card and PsyCross's messages, the
port's own (each on the standard error too, `alphaville_error`), and a
crash. It costs nothing while the game plays: a line when something goes
wrong, and the crash handler does nothing until a crash. Warnings and
errors are in the file at once, so a program that then stops has them.

A crash is written as the signal or exception, the address the program
reached for, and the stack:

- Windows: each place by its function, from the `alphaville.pdb` the
  package has, and its offset in the module. A message box then says where
  the log is. A parameter the C library refuses (exception `0xc000000d`)
  and `abort()` (`0x40000015`) are written the same way, from where they
  were called; without that the library ends the program at once
  (`0xc0000409`) and nothing is written.
- macOS: by function.
- Linux: by address. The program is at a fixed address
  ([architecture](architecture.md#64-bit-hosts)) and the package does not
  strip it, so `addr2line -f -e alphaville ADDRESS`, in the same package,
  names the function.
- The web: no file; the browser's console has the messages and the error.

Under AddressSanitizer its own report takes the handler's place.

### What the frames cost, from a player: `--frame-report`

`--frame-report SECONDS` (1 to 60), in every build, writes a line to the
log (and the standard error) for every `SECONDS` of the frames drawn,
wherever they are (the title, the menus, a flight; `src/game/frame_report.c`):

```
alphaville: frame report: 2560x1080 drawn at 2560x1080, preset=custom resolution=100 upscale=sharp drawdistance=farther mipmapping=on msaa=on vertices=native bilinear=off pixellighting=on depthbuffer=on framerate=deltatime widescreen=on trace=off; 600 frames in 5.0 s, 120.0 a second, 0 in the menus; frame median 8.33 90% 8.39; cpu median 1.71 90% 2.10; gpu median 5.70 90% 5.82; game median 0.61 90% 0.63; parse median 0.44 90% 0.47; far median 0.00 90% 0.33; upload median 0.05 90% 0.07; draw median 0.18 90% 0.20; vram median 0.00 90% 0.03; readback median 0.00 90% 0.00; swap median 6.82 90% 6.90; draws median 57 90% 63; vertices median 23976 90% 24099; farcopies 2706
```

The window's drawing size in pixels and the size the screen is drawn at
(the setting `resolution`); the preset (`custom` once a setting
is changed from it) and the settings that change what a frame
costs, as they are in effect at the line's end (`alphaville.cfg`'s names); the frames, the
frames a second and how many of them were the title's or the menus'
screens; then the median and the 90th percentile, in milliseconds, of a
frame's time (from the frame before to it: what a display shows), the main
thread's CPU time (to a microsecond or so on every system: on Windows from
the thread's cycles, where the system's thread times count in steps of
15.6 ms), and the GPU's (a timer query about the frame's GL commands; none
where the GL has none); the same of the frame's parts on the main thread,
as [`--frame-times`](#what-a-frame-costs---frame-times) names them (`game`
to `swap`: what the game's drawing, PsyCross's parsing, the far copies, the
vertices' upload, the draw calls, VRAM's uploads, the read-backs and the
swap each took, which says where a slow frame's time goes: `trace=on`'s
record of every polygon is in `parse`); the GL's draw
calls and vertices a frame; and the far ground's averaged copies made in
those seconds
([draw distance](draw-distance.md#the-meshes-mipmapped-copies)). A player who
finds a setting slow flies with it, looking where it is slow, for a line's
seconds or more, changes the setting (F1) and flies again, and sends the
log, which is written anew at each start: each line says what it was
measured with. A development build's
`--frame-times` takes the same timer queries: the two are not given
together.

## Cutting a release

1. Merge what goes in into `main`, with CI green.
2. Tag it and push the tag: `git tag v0.1.0 && git push origin v0.1.0`.
3. The release workflow (`.github/workflows/release.yml`) builds every
   platform with the version from the tag (it calls `build.yml`) and makes
   a **draft** release of the tag with the archives attached and notes
   generated from the merged pull requests.
4. Read the draft on the releases page, edit its notes, and publish it.
5. The macOS package: run the build workflow by hand on the tag with its
   version (`gh workflow run build.yml --ref v0.1.0 -f version=0.1.0`). Its
   job waits for one of GitHub's Apple silicon runners, which can take
   hours, so the release does not wait for it; when it is done, attach the
   artifact's archive (`gh release upload v0.1.0 alphaville-0.1.0-macos-arm64.tar.gz`).

A failed build makes no draft; delete the tag (`git push origin :v0.1.0`),
fix, and tag again.

The suite with the discs runs on macOS ([testing](testing.md)): USA's for
every test, each other release's for its `release-*` tests. CI builds the
other platforms' packages and runs what needs no disc. The packages are
played on their own systems after the release, and what turns up there is
fixed in a patch release (`v0.2.1`), cut the same way.

## CI caches

`build.yml` keeps what a run would download or compile again, and only
`main` writes them (a pull request reads main's):

| Cache | What | Key |
|---|---|---|
| Gradle | setup-gradle's dependencies and wrapper distributions | its own |
| ccache | every CMake job: Linux x64 and x86, Checks, OpenGL ES, Windows (the Visual Studio generator, with ccache as `cl.exe` and the debug information in the objects, `/Z7`), macOS, and the Android NDK build | per job |
| vcpkg | SDL2's binary packages on Windows | vcpkg's version and triplet |

Measured and left out: the Android SDK packages and the emulator's AVD
snapshot (restoring them took as long as what they saved), and the web
job's ccache and emsdk cache (emcc's objects did not hit; setup-emsdk's
cache gets a 400 from the cache service).

A release (a tag, `release.yml`) reads the dependency caches, whose
contents are checked by hashes, and uses no compiler cache: every object
of a package is compiled in that run, and Windows keeps `/Zi`. A tag does
not write any cache. `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT` is set only by
the caching jobs.

## Development builds

`-DALPHAVILLE_DEVELOPMENT=ON` makes a development build: what only those
who test the port need, never in a package. It compiles `src/game/develop.c`
and the development versions of game code in `src/game/develop/<program>/`,
written as replacements ([architecture](architecture.md#replacing-game-code)),
with the replacements of `src/game/replace/` in the same unit where both
have one.

PsyCross's own debug keys act only in a development build: F3 its
filtering of the console's textures, F4 which controller the keyboard is,
F5 and F6 its precision correction's flags, F12 a screenshot
(`SCREENSHOT.BMP` in the working folder), and Backspace held the wait for
the display off. A player's build turns them off (`g_dbg_keys`).

### Reaching a mission: `--mission N`

```
alphaville --mission 7
```

(on the web, the page's address with `?mission=7`) starts mission N as the
game's FREE MISSION list does, without the boot program's screens (the
Namco logo and the title's second screen, while the data load), the intro
movie and the menus: the game program starts in the movie's place, and the
title's first frame
starts the mission, at the middle level, with the first aircraft line-up and
the aircraft the save has unlocked. The game then shows the mission's
briefing (Start, or ✕ through it), the take-off menu, the aircraft
selection, and flies it. N is 1 to 33 in the FREE MISSION list's order
(the game's mission number plus one); 14, 18 and 20 are not missions. The
mission's name is printed when it starts.

It is the level select's start ([extras](extras.md)), the game's own path
to a mission with the free mission flag set: a mission the save has
reached goes back after its flight to the title's FREE MISSION screen, as
from the list; any other leaves the save's progress as it was, and the
title opens at its top menu.

With `--fly` too (`?mission=7&fly` on the web), the game goes from the
title straight to the flight, as the aircraft selection does when an
aircraft is chosen: in the aircraft its cursor starts on, without a
wingman. The player flies about three and a half seconds of the game's
time after the start, where the menus take some fourteen to eighteen. The
game's state is then the menus', but for what they keep for the save (the
mission marked seen, the aircraft's count of flights, the save file's copy
of the slot). A development build prints when the player starts flying
(`mission N flies`).

Checked on the web build (headless Chrome, ✕ pressed every three seconds,
nobody flying): all 30 missions start, show their briefing, take-off menu
(wingman choice where there is one) and aircraft selection, and reach the
flight, which draws its terrain, sky, targets and instruments; left
unflown, some crash into the ground or sea (MISSION FAILED), as on the
console. Their ends: [the campaign, checked](#the-campaign-checked).

### The Extras' tests: `--title`, `--save-title` and `--unlock`

`--title` reaches the title's top menu as `--mission` reaches the mission,
without the boot program's screens and the intro movie, for a script to
use the settings menu's Extras there ([extras](extras.md)).
`--save-title` writes the save each time the title's top menu (or the
FREE MISSION list after a free mission) is reached, as the FREE MISSION
list's Save writes it, and prints the card's status and a digest of the
file written (`the save written at the title`). `--unlock` gives the
save's progress in memory, at the title's first frame, as after the
campaign won in both line-ups: FREE MISSION offered, every mission
reached and every aircraft offered. The level select's tests use them to
find the save's file the same after a mission the save has not reached,
and the mission's records kept in it after one it has
([testing](testing.md)).

### Ending a mission: F7, F8 and `--finish`

In the flight, F7 ends the mission as won and F8 as lost, through the
game's own end of it (`src/game/develop/dat00/flt_main.c`): won is what the
flight does when its last target falls (the phase accomplished), lost what
a mission's events do when its failures reach the mission's limit (the
phase failed, the result not ok). Only while the player flies: not in the
take-off, a pause or the replay. What follows is the game's: the message,
the replay (Start ends it), the debrief, the rank, the money and new
aircraft, the next briefing, the endings. The landing a few missions offer
once won ends either way as when its approach runs out of time (the
landing failed, the mission still won), which the game itself takes a minute and
a half to do.

```
alphaville --finish won:5
```

does the same to every flight, and to every landing, once the player has
flown it so many seconds of the game's time (30 steps a second, so the
same game step at every logic rate), pauses aside (5 when not given; `?finish=won:5`
on the web). Each end is printed with the mission's number, as `--mission`
numbers it, and the seconds since the start.

### Pressing buttons: `--press` and `--script`

```
alphaville --finish won --press cross:3,start:5
```

presses the controller's ✕ every 3 seconds and Start every 5, for a tenth
of a second each time (buttons named as in `controls.cfg`, at most eight,
each a quarter of a second apart or more; `?press=cross:3,start:5` on the
web). With `--finish won`, that plays the campaign from the title to its
end with nobody at the keys: the first choice of every menu, the briefings
read through, each flight won after five seconds of flying, the replay
ended, the next mission chosen. The keys and a controller still work
between the presses, to choose otherwise (a branch, a save).

`--script FILE` presses buttons at given times, for a run that has to
choose: each line is `SECONDS BUTTON` (pressed once, so many seconds after
the start) or `SECONDS every BUTTON:S,...` (those pressed every so often
from then on, in the place of `--press`; `every off` for none), the times
in order, `#` starting a comment. The game's loads take no time on the
port, so a run plays the same from one start to the next, near enough for
a script written from the frames of an earlier run (`--shots`). Not on
the web.

A line `SECONDS pad NAME VALUE` moves a game controller of the script's
own, which SDL makes (a virtual one, SDL 2.24 or later) and the game takes
in the place of any other: `NAME` is SDL's name of a button (`a`, `y`,
`back`, `rightstick`, `leftshoulder`, `dpup`), `VALUE` 1 or 0; of a
stick's axis (`leftx`, `lefty`, `rightx`, `righty`), `VALUE` from -1 to 1,
up and left negative; or of a trigger (`lefttrigger`, `righttrigger`),
`VALUE` from 0, at rest, to 1, pulled all the way. It stays so until
another line changes it; the game sees it a game step (a 30th of a
second) after the line's time, at its next read of the controls. What
it does goes through `controls.cfg`
as a player's controller would, in analog mode:

```
5 pad lefty -1     # the left stick up, five seconds in
6 pad lefty 0
8 pad y 1          # △ held two seconds
10 pad y 0
```

In a development build, `SECONDS steer on` (to `SECONDS steer off`) moves
the script's left stick by itself: at each of the game's steps it rolls
the player's aircraft to put its target (the one its missiles lock on, or
the HUD's, or else the nearest it can take) above the nose and pulls
toward it, in eighths of the stick's travel, fires a missile (B) when
locked on, one each one and a half seconds at most, and prints each
change as a pad line at its time
(`alphaville: steer: 14.366 pad leftx 0.5`). With the console's logic
only, whose state at the game's steps is the game's. Those lines in the
place of the steer lines fly the same flight with any logic:
`tools/steer.py ALPHAVILLE DISC N SCRIPT OUT` writes such a script, as
`tests/scripts/hits-*.txt` were.

A line `SECONDS window WxH` resizes the window, as a player dragging its
corner does (`6 window 600x1000`), `SECONDS key NAME` presses a key
and lets it go (`6 key F9`; SDL's names, spaces and all: `6 key AC Back`
is Android's back button), `SECONDS mouse X Y` puts the settings menu's
pointer at a place given as fractions of the window, there from then on
whatever the system's pointer does (`7 mouse 0.5 0.5`), and `SECONDS set KEY VALUE`
changes a setting as its key or the settings menu does (`6 set vertices
precise`; [settings](settings.md#changed-during-play)): saved, and in
effect at the next frame or step of the game's; `set preset console`
sets every setting of the preset at once, and its controls.

A line `SECONDS touch FINGER X Y` puts a finger (a number) on the screen
at `X`, `Y`, fractions of the window's width and height from its top
left, or moves it there if it is down; `SECONDS touch FINGER CONTROL` puts
it in the middle of a touch control (`cross`, `l1`, `start`, `menu`;
[controls](controls.md#touch)), and `SECONDS touch FINGER up` lifts it.
The game sees a finger when it sees a pad line of the same time. The touch
controls log what the fingers do (`alphaville: touch: down on cross`).
`SECONDS context lose` deletes the GL context and makes another, as an
Android device that does not keep it while the game is in the background
does: every object of PsyCross's and the overlay's is made again in the
new one ([android](android.md#the-lifecycle)).

```
0.5 touch 1 0.2 0.75   # a finger on the stick's side: the stick
5 touch 1 0.2 0.45     # pushed up, past its ring
6 touch 1 up
7 touch 2 cross        # ✕ held half a second
7.5 touch 2 up
```

### Logs of the flight: `--log`

`--log state,camera,speed,drawn,clock,events,placed,player,others,replay,aim,settings,display,cost,hud,target,filters,trace` (any of them) prints a line once a frame
of the game while the player flies, in the replay after a mission and in
the title's demo, numbered by the game's frames (`drawn` once a frame
drawn). A development build also says when the replay starts (`mission N
replays`) and the demo (`the demo plays`), with the count of the frames
drawn so far, which `--trace-motion` counts by:

- `state`: a digest of the game's state, every 30 frames: each actor's
  flags, health, place, attitude and speed, the missiles' and the gun's
  rounds' places, and the player's target, each frame's chained to the
  last; the flight's phase and its time, the BIOS's random numbers' state,
  the map's scroll, and the replay's (its recorded frame, its view, its
  loops) and the demo's count of buttons. Two runs that play the game the same print
  the same; a change of the view alone (a camera the port adds) leaves it
  as it was.
- `camera`: the game's time; the camera's mode (the game's `cam_mode`:
  1 the cockpit, 2 behind the aircraft, 3 the kill camera, 0 the game's
  own) and actor; the way it looks and the way the player's aircraft
  points, each 4096 long; its place from the aircraft's; and the player's
  target (its actor, -1 for none) and the way to it from the camera; the
  camera's up axis and the aircraft's; and whether the aircraft was drawn
  from its whole model (`model=replay`).
  While the look turns the view, a `view` line follows: the HUD's middle
  shown or not and its shift, the radio's packets kept on the screen, and
  behind the aircraft where it was drawn and how many faces' backs; and a
  `boxes` line: the target boxes the game listed, those on the view's
  screen, and those the view added.
- `speed`: the game's time; the player's speed as the throttle sets it
  (the word `plr_throttle` steps, over 4096) and the analog throttle the
  game reads (-4096 all the way forward, 0 at rest or from the buttons).
- `drawn`: each frame drawn in the flight, the game's update's or one
  between two ([plan](refresh-rate.md)): how far between the last two
  updates it was placed (of 4096), the camera's place and the way it looks,
  the player's place, the HUD's first target box (its target, -1 for none,
  and its corner) and the heading, pitch and roll its ladder shows, whether
  the aircraft behind the camera was drawn in the look's turned view,
  the first other actor that moved in the last update (its slot, 0 for
  none) and its place, where the first box's corner is drawn, with its
  part of a pixel (`boxat`), and the HUD's middle under the look (`nose`):
  whether the view is turned, whether the middle is shown, and how far it
  is moved from where the game draws it, in pixels with their part (0 when
  the view is not turned).

- `clock`: the game's step counts (`sys_frame_count`, `flt_phase_time`,
  `plr_stage_time`) against the logic's clock
  ([architecture](architecture.md#the-clock)), in every phase of the
  flight: `NAME at N` when the count's time is at a multiple of 30 (a
  second of the game's), in the logic step that holds it, with the clock's
  time at the step's start, in game steps since the program started, and
  the step's length; `NAME set N` when the game set the count (a phase or a
  stage begun), with the time at the end of the step that did. Not while
  paused.
- `events`: what the game does at a time
  ([architecture](architecture.md#what-the-clock-runs)), one line each,
  `NAME N: HOW time T dt N/D`: the player's track logged (`track`, with
  the mode's count), a radio message or a banner taken (`message`,
  `banner`, with its number), the hold of a message's or an alarm's
  priority run out (`message-hold`, `alarm-hold`), an alarm's second sound
  (`alarm-second`), and a sound a frame between was kept from starting
  again (`sound-again`). `HOW` says what did it: `step`, the game's own
  step; `clock`, the port's code at a time the clock opened; `frame`, the
  game's HUD as a step's frame was drawn; `between`, its HUD in a frame
  between. The time is the clock's at the logic step's start, or at its
  end for the HUD's, which reads the counts the step has come to.
- `placed`: with `--trace-fine`, below: where each frame draws the things
  the clock steps in finer units, written to its file.
- `player`: the player's aircraft on the clock
  ([architecture](architecture.md#the-player-on-the-clock)), while the
  player flies. `player: frame N: place X Y Z angles P Y R speed S rates
  R P Y`: as each game step leaves it. `player: drawn T logic L
  clock|poses: place ... turn ... camera ... forward ... ms M`: as each
  frame draws it: the time its state is of, in game steps, and the time
  the logic has come to; `clock` when it is the logic's own of the frame,
  `poses` when placed between its last two; its place and angles with
  their fractions, the camera's place and direction, and the game's time
  to the logic step. `player: input logic L ms M: held H axes ...`: the
  controls the game reads changed, in the logic step that starts at `L`.
- `others`: the other actors and the views after the flight on the clock
  ([architecture](architecture.md#the-other-actors-on-the-clock)), in
  every phase of the flight but the replay, not in the demo. `others:
  step N logic L shows L phase P how 0 camera X Y Z forward X Y Z player
  X Y Z P Y R actors SLOT:X,Y,Z,P,Y,R ...`: as each game step leaves them
  (each actor alive and drawn); `others: frame ...`, the same as each
  frame draws them: the time the logic has come to and the time the
  frame shows, both in game steps, and `how`, the sum of 1 (the poses
  placed), 2 (the camera placed), 4 (the player's aircraft from the
  logic), 8 (placed ahead of the last poses, at the logic's time), 16
  (the player's aircraft drawn), 32 (paused) and 64 (a recording placed
  toward its next frame, read ahead).
- `replay`: the same lines, `replay:` for `others:`, in the replay after
  a mission and in the title's demo
  ([architecture](architecture.md#the-replays-and-the-demo)).
- `aim`: the gun's lead mark and the first target box as each frame
  draws them, while the player flies
  ([architecture](architecture.md#the-aim)). `aim: frame N logic L shows S
  lead D X Y steps Q box T X Y`: the time the logic has come to and the
  time the frame shows; whether the mark was worked out this frame (1),
  and its place from the screen's middle; the round's flight to the target
  in game steps (the age of the ring's entry it shows; -1 for no target);
  the first box's target (-1 for none) and its corner with its part of a
  pixel. `aim: frame N missiles SLOT:TARGET ...`: each missile in flight
  toward a target.
- `display`: with `framerate=deltatime` (or `--logic-dt display:...`), each
  frame of the display's as the logic's step takes it: its time in ms,
  the display's rate, how it was taken (on time, measured, a wait,
  capped, the shortest) and the step it made
  ([architecture](architecture.md#the-displays-own-steps)). A run's
  output is a file `--logic-dt display:R:FILE` plays back: a playtest's
  frames, under `--fast`, against the console's logic.
- `settings`: every frame drawn, anywhere in the game, counted from the
  first: the settings in effect as it was drawn (`preset=modern
  vertices=native ...`),
  then what they changed in it: the meshes drawn, the polygons' vertices
  placed between the console's pixels and the polygons drawn in
  perspective (each of all), the samples of a pixel of the screen's render
  target (`msaa`), the ground's far faces given their whole picture
  (`mipmapping`), the view's size in the console's pixels (`widescreen`), the
  HUD's corners at the window's (`hud`) and its lines' width (`thinlines`),
  the 2D primitives whose textures were drawn sharp (`sharpbilinear`),
  the player's aircraft from its whole model (`model`), the frames the
  trace keeps (`trace`), the sound's resampling (`resample`: 0 the
  console's, 1 linear, 2 sinc), what was drawn past the console's distances
  (`drawdistance`: `past cells N faces N objects N models N effects N`, the
  ground's cells and their faces, the map's objects, the aircraft, ground
  units and missiles, and the effects); the flight's frames, updates
  and logic steps so far (`framerate`); the pictures, the
  text's primitives and the movie's quads drawn filtered (`pictures`,
  `text`, `movies`: `pictures N text N movie N`); and the game's models
  of the player's aircraft drawn, the player's own model drawn for them,
  its triangles, those textured and those lit per pixel (`player N
  replaced N triangles N textured N pixel N` at the line's end,
  [models](models.md)). A change during play prints
  `setting: KEY=VALUE` when it is saved and `setting: KEY=VALUE in
  effect` when it is put in effect, before the frame it is drawn with.
- `cost`: every frame drawn in the flight, its replay and the demo, what it
  cost the GL, counted by PsyCross from the scene's start to its swap
  (`PsyX_FrameCost`): `cost: frame N draws N vertices N tables N states N
  uniforms N uploads N writes N readbacks N farcopies N`, the GL's draw
  calls, the vertices given it, the tables drawn (an upload of vertices
  each), the changes of its state between the draws (shader, texture,
  blending, scissor, depth test, render target), the uniform values set,
  VRAM's texture uploaded whole, the game's writes to VRAM (images loaded,
  moved, cleared), the pictures read back from the GPU, and the far
  ground's averaged copies made ([draw distance](draw-distance.md#the-meshes-mipmapped-copies)).
  The `frame-cost` tests keep them within bounds ([testing](testing.md)).
- `filters`: `filters: frame: pictures N text N movie N` for each frame
  that draws any of them filtered (`pictures`, `text`, `movies`;
  [2D filters](filters.md)).
- `hud`: every frame drawn in the flight, the HUD's packets and where each
  is drawn: `hud: frame N: update|between share N turned 0|1 nose 0|1 X Y
  parts NAME.N X Y ...`, whether the view is turned and the HUD's middle
  moved by (X, Y) pixels, then each packet by its name in the game's HUD
  (`spd.strip`, `ladder.3`, `gauge.l0`, `radar.blip.2`, `arrow.1`, ...;
  `other.CODE` for one not named) and its first corner's place in the
  console's pixels, with what PsyCross adds to it (its moved set, its
  anchor, its nudges), those not drawn left out. The `hud-look` tests
  check it ([testing](testing.md)).
- `target`: each change of the player's target, and each press of the
  target button, in the frame of the game's step the HUD made it in:
  `target: frame N at S s: BEFORE to AFTER: WHY`, the actors' slots (-1
  for none) and why: `next` or `previous` (a press), or the game's own
  change (`picked`, a target taken with none; `gone`, one no longer to
  take, destroyed; `lost`, one off the screen for a second while an enemy
  is on it; `gone,picked` and `lost,picked`, the next taken at once;
  [settings](settings.md), `retarget`); and in each game step's frame with
  a target, where its box's middle is in the console's pixels (past 0 and
  320, 240 in a wide view's margins): `target box: frame N: T at X Y`, or
  `T off` when it has none (it is not on the screen). The `retarget` tests check it.
- `trace`: the game as an emulator traces the console's
  ([below](#the-consoles-game-a-trace-and-a-movie)).

### The console's game: a trace and a movie

`--log trace` prints, from the flight's first controller read (the
game's `pad_decode_all`, with the flight's phase not 0) to its last (the
game's mode is the flight's, `sys_mode` 4: after it the next mode's reads
count on), at each read of a game step:

    trace: STEP start seed=S level=L ac_set=A stage=S ... expert=E
    trace: STEP heap used=U replay=R
    trace: STEP pad RECORD
    trace: STEP state seed=S phase=P
    trace: STEP actorN flags=F hp=H target=T x=X y=Y z=Z pitch=P yaw=Y roll=R speed=V
    trace: STEP tgtN hdg=D

`start` comes once, at the first read: the random seed and what the
menus chose for the flight (the game state's difficulty, aircraft,
wingman, route, controls and so on), which `--fly` must choose alike.
`heap` follows it: the bytes the flight took from the game's heap,
counted at the console's sizes, and the steps the replay records, which
the rest of the heap gives
([architecture](architecture.md#the-heap-at-the-consoles-sizes)).
`RECORD` is the controller's eight bytes as the
game decodes them (the status, the controller's type, the buttons, the
analog bytes), in hex. The `state` and `actor` lines come every
`--trace-every N` steps (15), for each actor the game's table has in use
(its flags not 0; 0 is the player's record), with the values the game's
next step starts from; `tgtN` is the heading difference its target record
keeps, if it has one (the player's is record 0; an actor not placed by
the mission, a missile or debris, has none). The game leaves that as the
memory held it until it writes it, and can read it before
([architecture](architecture.md#memory-the-game-reads-before-writing)),
so it has a line of its own.

An emulator running the console's own game prints the same lines from
the same point, so the two compare line for line with Stagecoach's
`dtcheck.py same CONSOLE PORT --line 'trace: (?P<step>\d+)
(?P<key>(?!pad|init)[a-z]\w*) .*' --each`, which says for each actor the
first step it differs and how
([Stagecoach](https://github.com/phoenix-nagase/stagecoach/blob/main/docs/console-traces.md)).
The emulator's trace adds `initactorN` and `inittgtN` lines after
`start`: the actor slots' records (but the player's), used or not, and
the target records, word for word as the flight starts with them
(`wK=V`, word K in hex). The flight's resets leave some of their words as
the memory held them, and the game reads them before writing them (a
target record's heading difference and its bearing to the target, a slot
an actor is placed in later), so on the console they hold what the menus
left there: words of the menus' drawing.

`--trace-dump N` adds actor N's whole record, in words: `trace: STEP
dumpN w0=... w1=...` (its layout, whole numbers only, is the console's).
`--trace-own` prints, once at the start, the records as the port's own
memory holds them before a movie's init lines are set (`ownactorN`,
`owntgtN`), for tools to tell which of the console's words differ.

`--movie FILE` plays a recorded controller, as tool-assisted runs do:
the `pad` lines of a trace (this program's or the emulator's), each
record given to the game from its step until the next, in the place of
the controllers. While it plays, the port's own additions to the
controls (the throttle's and the rudder's axes, the target view's hold)
are left out, as the console has none. A trace's `start` and `init`
lines are set at the first read: the random seed the console's game flew
with (the game seeds its generator nowhere before a flight, so the seed
is what the console's menus left, which `--fly` skips) and its records'
words, leftover memory and all, so that the two start alike; an `init`
line may give all of a record's words or a few. A flight scripted with
`--script` and traced is a movie: played on the console's game, it gives
the same flight there. The settings that change the game (`framerate`,
`drawdistance`, `retarget`) must be the console's for the two to agree.
The `console-N` tests check missions against traces of the console's
game ([testing](testing.md)).

### The logic's steps: `--logic-dt`

`--logic-dt N` or `N/D` steps the flight's logic by the clock
([architecture](architecture.md#the-clock)), each step `N/D` of the
game's own, a 30th of a second, whatever `framerate` says in the settings: `1`
is the game's step by way of the clock, `1/2` two logic steps for each of
the game's (60 a second), `5/24` 144 a second, `3/2` 20; from `1/32` to
`4`. With steps shorter than the game's a frame is drawn for each, those
that complete no game step between the last two, as `--draws` draws them
(which, given too, counts the frames itself and leaves the logic the
console's). The length is fixed, not the display's: in a normal run a
half step on a 120 Hz display plays the game twice as fast; it is for
tests under `--fast`. `--quit` prints the logic steps and the game's,
and of the player's step shared among them
([architecture](architecture.md#the-player-on-the-clock)) the shares,
the frames drawn from them, and the game steps that were the game's own,
summed over a change of the controls, or left to the game's step, with
the first of those.

`--logic-dt display:R` steps it as `framerate=deltatime` does on a display of
`R` a second, each frame's step its own length, but the frames' times
given rather than measured: they go through the same conversion as the
measured ones ([architecture](architecture.md#the-displays-own-steps)),
so a run under `--fast` plays what a display's timing makes of the game.
`display:R` alone is every frame on time; `display:R:jitter` draws the
times from a fixed sequence of numbers, the same each run: most frames on
time give or take 5%, one in eight off by more (a display whose rate
varies), one in twenty-two or three frames long (frames dropped), one in
three hundred a hitch of 45 to 105 ms (longer than a game step), runs of
frames that took no time (vertical sync off) and now and then a wait of
half a second (the window moved); `display:R:vrr` is a display whose
rate varies (variable refresh), up to `R`: each frame as long as the
game took to have it ready, from 48 a second to `R`, the rate drifting
toward another every half second to two seconds; `display:R:free` is
vertical sync off with no frame limiter, frames from a fifth of a
millisecond to 8 (a third under one), now and then 10 to 25;
`display:R:slow` is a computer that draws 20 to 29 frames a second, each
longer than a game step; `display:R:stall` is frames on time and every 8
seconds a stall of 3 seconds, a tenth, 5 and 0.6 in turn (the window
dragged, the program stopped); `display:R:FILE` takes the times from a
file, a frame's in ms on each line, again and again (a frame log of a
real display, say). Several rates, `display:60,165,120,144:jitter`, change
the display to the next every 10 seconds of the frames' time (the window
dragged to another display). `--quit` prints the clock's time and the
frames taken as on time, measured, waits, capped at a game step and the
shortest, and the calls of the game's frame that ran no game step.

With steps shorter than the game's a script's `pad` lines are applied to
the logic step: the game's time goes on a game step at a time, and a
line's time may lie between two; the logic step that holds the time a
game step after it sees it. `--pad-steps` applies them at the game's steps, as the
console's logic takes them: the game is then the console's, state for
state, at any step length.

### The amounts per step: `--trace-fine`

`--trace-fine PATH` writes to `PATH` the things the logic's clock steps
in finer units ([architecture](architecture.md#amounts-per-step)): the
gun's rounds, the missiles, the debris and the sprites, a line for each
at every logic step of the flight:

```
WHAT TIME KIND SLOT: VALUES by RATES
```

`TIME` is the fine time, in game steps; the values are a round's place and
age, a missile's place, angles and age, a debris piece's place, two
angles and life, a sprite's place, age, fade and radius, in the game's
units with their fractions; the rates are theirs a game step. `at` is the
thing as a logic step leaves it (one that runs no game step, or goes on
past one); `arrived`, as it came to a whole time, before the game's step;
`seated`, the game's record after that step, with the amounts of the step
that begins in the rates' place; `made`, the same for a thing new there.
With `--log placed` each frame drawn adds `drawn`, the values it draws the
thing with and the time they are of, or `drawn-new` for a thing not there
yet at that time. `--quit` prints, for each kind, how many arrived where
the game's step put them and how many were off. `tests/fine.py` reads the
file.

### Running fast: `--fast` and `--quit`

`--fast` runs the game on its own time, as fast as the computer can: the
window hidden, no sound device, a vertical blank made at each wait instead
of by the clock ([architecture](architecture.md#the-frame)). The times the
switches take and print are the game's (its vertical blanks, sixty a
second), as in a normal run, where they follow the clock. On an Apple M1 a
run goes about ten times faster than real time: the campaign, from the
title through its ending, in some ninety seconds. Not on the web.

`--quit SECONDS` ends the program, with status 0, once the game's time
reaches `SECONDS`: for a test, which has to stop.

The environment variable `ALPHAVILLE_PREFS` names another folder for the
settings and saves, made if it is not there, instead of the player's.

### Frames between the game's: `--draws`, `--menus-rate`, `--trace-draw` and `--trace-motion`

`--draws N` draws `N` frames of the flight (its replay and the title's
demo too) for each of the game's updates,
by count rather than by the clock, as `framerate=interpolation` draws them
between ([settings](settings.md), [plan](refresh-rate.md)): for a test
under `--fast`, where there is no display to keep pace with
(`framerate=interpolation` alone draws two there). `--quit` then prints the
frames drawn, the updates, and how many updates were drawn in how many
frames; and the things placed between two updates and those drawn where
they are, of them those in a recording's frames; and the same for the
effects (the smoke, the explosions, the shadow, the debris), each drawn
where it is at its first update.

`--menus-rate R` (60 to 480; 120 when not given) is the display the menus
are drawn for under `--fast` with `framerate=interpolation`: its frames at each
`R`th of a second, the game's updates at each 60th, each frame drawn at its
share of the way between the last two ([plan](refresh-rate.md)). `--quit`
then prints the menus' frames shown, their updates, the frames between,
and what PsyCross kept and drew again: the scenes, the cuts, the
primitives and those found in the scene before.

`--trace-draw SECONDS[:UPDATES]` compares the game's memory before and
after the flight's drawing (`flt_draw`), from the game's time `SECONDS`
for `UPDATES` of its frames (30 by default), only the frames between with
`--draws`, and prints each range of bytes the drawing changed. With the
build's executable, `tools/drawtrace.py OUTPUT EXECUTABLE` names them: the
symbol each falls in, or the function that took that block of the game's
heap, and whether it is PsyCross's or the game's. What a frame between
changes must be only what the next frame builds again (packets, ordering
tables), never what the game reads.

`--trace-motion PATH[:FROM:COUNT]` writes PsyCross's motion trace to
`PATH` for each frame of the flight drawn from the frame `FROM` for
`COUNT` frames (all of them when not given; the last two colons' numbers,
so that a path on Windows keeps its drive's, `C:/...`); with `--trace-menus`, of the
menus' frames shown instead, labelled `menu N update` and `menu N
between` (with `framerate=console` too, each the game's own); `trace=on` in the settings
keeps it in any build, for F9 to write ([settings](settings.md)). Each
frame is a line `S NUMBER LABEL`, Alphaville's label `frame N update` or
`frame N between`, and `share S` (how far between the game's frames, of
4096), then a line for every polygon, line and sprite of the display's
lists:

```
P LIST CODE TEXTURE PERSPECTIVE CORNERS X Y GROUP:OBJECT:VERTEX ... [PAGE PALETTE U V DEPTH ...]
```

the list it was drawn from, its GPU code and texture (page and palette, in
hex), 1 if its texture is in perspective, and for each corner where it is
drawn, in the console's pixels to the hundredth, and the vertex it was
drawn at, or `-` for none; then, for a textured one, its texture page and
palette as the GPU has them (in hex), and for each corner its place in the
texture, `U` and `V` (0 to 255), and its depth for the texture's
perspective (0 for none); a sprite's one corner is its top left. Traces
written before 0.5 end at the corners. A polygon of a mesh (the ground and
the models with `vertices=native`) that reaches behind the camera has its corners there
written where their lines through the camera meet the screen's plane, with
their depths, negative behind it: the polygon is drawn as far as the
depth 1. Lines `N ID NAME` at the top name
the groups (the sky, the ground, the buildings, the other things, the
aircraft behind the camera, the HUD) and the lists. `tools/motion.py PATH`
follows each polygon from frame to frame by its vertices and prints, for
each kind, how far its corners bend from the line through the frames
before and after (0 for a polygon moving evenly, half a step for one that
steps on one frame and not the next), how many go in and out of
perspective, how many corners were drawn at another group's vertex, and
how many at the game's whole pixel in a polygon whose other corners have
their vertices; `--worst N` lists the worst of each, with the frame. A
corner more than 4096 pixels off the screen, as of a mesh passing beside
the camera, is not followed.

`tools/motion.py PATH --texels` follows the textures instead of the
polygons: places in each texture, every 16 texels (`--texels STEP`),
where the GPU draws them (in perspective, from the polygon whose texture
holds them), from frame to frame whatever polygon draws them. It prints
for each kind how far they bend, and the jumps: how far those bend whose
polygon is not the same in the three frames, as where the game cuts the
ground's cells finer as they come closer; `--worst N` lists the worst
jumps and bends, with the frame, the texture, the place in it, its depth
and the polygons that drew it.

`--quit` prints how many meshes PsyCross drew
([architecture](architecture.md#resolution); the ground, the buildings and
the models, with `vertices=native`), their polygons and how many were left
out, and how many faces of the ground and the buildings, and of the
models, were given as meshes and how many found no packet left for the
frame; and the effects given as meshes, by kind (the rounds, the sprites,
the exhausts' triangles, the debris, the rain's lines, the stars).
`--models-polygons` leaves the models the game's polygons, projected
by the geometry coprocessor, while the ground stays meshes: the tests
compare the models drawn both ways with it, over the same ground.
`--effects-polygons` does the same for the effects: the game's lines,
tiles and polygons, over the ground and the models as meshes.
`--camera-game` draws the meshes with the game's camera, its matrix in
4096ths, not the one kept in floating point
([native 3D](native-3d.md#the-camera-done)); `--quit` prints what the
cameras in floating point were made of (the player's attitude, the
direction to a place, whole angles, the look's turn, or the game's matrix
for want of another), how many were placed by their rotation behind an
aircraft, and how many frames were drawn with the game's camera because
the one kept was not the same. `--expert` starts `--mission`'s flight with
the game's expert controls, whatever the save's options say: the
aircraft's attitude is then a matrix the game turns each step, not three
angles.

### Pictures and crashes

`--shots DIR` (`DIR:SECONDS`; every second when not given, every frame
drawn for `DIR:0`; `DIR:SECONDS:FROM` from FROM seconds on) writes the frame
shown to `DIR` as a BMP every so many seconds, named by its number and the
milliseconds since the start, the menus' frames between included: to see
afterwards where an unattended run went. Not on the web, where the page is the picture.

A crash is written to the log and the standard error, with its stack, as
in every build ([the log](#the-log)).

`--window WxH` opens the window at that size (in the screen's points)
instead of 640x480: what each size draws can then be tested.

### What a frame costs: `--frame-times`

`--frame-times FROM:SECONDS` times each frame drawn while the game's time
is from `FROM` to `FROM` plus `SECONDS`, and at the end prints a line of
the window's size, the frames, and the median, the 90th percentile and the
mean, in milliseconds, of three times: the frame's (from the last frame to
it, the CPU's and the GPU's work overlapping; with `--fast`, what the
computer takes for it), the main thread's CPU time, and the GPU's, by a
timer query around the frame's GL commands (none where the GL has no
timer queries, as on the web). Two lines follow: the frame's parts, the
same three numbers of each, in milliseconds of the main thread's time
(`game`, the game's drawing, which builds its ordering tables and the
meshes; `parse`, PsyCross turning the tables into vertices; `far`, the far
ground's averaged copies made and uploaded; `upload`, the vertices given the
GL; `draw`, the draw calls; `vram`, VRAM's texture uploaded; `readback`,
pictures read back from the GPU; `swap`, the frame shown, which waits for
the GPU to be done with the frame before), what is left being the game's
logic and the rest; and the frame's counts, as
`--log cost` has them, their medians and the most of a frame.
`tools/frametime.py GAME DISC` runs a development build so in two heavy
scenes (the title's demo over its city, mission 16's canyon), at two window
sizes and with each graphics setting on its own, and prints the table of
[native 3D](native-3d.md#frame-cost); other scenes (mission 1's open sea,
missions 4, 25 and 7, many targets and much ground), settings together
(`drawdistance=far+msaa=off`), the display's frames and logic at a rate
(`--display 240`) and the parts and counts (`--parts`) are its options.

### What the game draws: `--gpudump`

`--gpudump FILE:SECONDS` writes what the game sends the GPU, from the
moment the game's time reaches `SECONDS`, for four vblanks (two of the
flight's frames), to `FILE` as a GPU dump: the format of the PlayStation
development community's
[GPUDUMP.md](https://github.com/ps1dev/standards/blob/main/GPUDUMP.md),
which emulators such as PCSX-Redux record and replay. The words are those
the console's libgpu would send: each primitive's packet, and the commands
libgpu builds for the drawing and display settings and for images. The dump
starts with the state: the VRAM, the display's settings and the drawing's.

`tools/gpudump.py list FILE` prints the commands one a line, decoded (the
primitive's kind, colours, vertices, texture coordinates, page and
palette); `tools/gpudump.py diff A B` shows the lines that differ between
two dumps, such as two builds' dumps of the same moment (`--fly` and
`--fast` make it the same moment).

### What the sound puts out: `--audio-out`

`--audio-out FILE.wav` writes every sample the SPU puts out, from the
start: the voices and the CD input's music and speech, after the master
volume, 16-bit stereo at 44,100 a second, as the sound device is given
them. With `--fast` it is the game's own time's, so two runs with
different settings give files of the same length, sample for sample in
step. The file's header is written after each part, so it is whole when the
game quits. `tests/sound.py A.wav B.wav ...` prints each file's levels in
bands of frequency, in dB of a full-scale sine; the `sound-linear` and
`sound-sinc` tests compare `resample`'s values so
([testing](testing.md)).

## The campaign, checked

On macOS (Apple silicon: the 64-bit native build), with a development
build, every mission was started, flown five seconds and ended as won, and
what followed watched in frames taken every few seconds (`--shots`).

The campaign: `--finish won:5 --press cross:3,start:5` from a fresh start
plays it through its first choices, nineteen missions from the opening
briefing to an ending, in about eighteen minutes; each debrief, the rank,
the money and the aircraft unlocked, and the next briefing follow as on the
console. A second run took the other side of a branch (mission 8 for 7, by
a press of down at the choice). The eleven missions the first choices pass
by were started with `--mission N`, with the same presses: won, each goes
through its debrief back to the FREE MISSION list, as the game does for a
free mission.

| Missions | Reached by | Ends cleanly |
|---|---|---|
| 1 2 3 4 6 7 9 10 12 13 15 16 17 19 22 25 28 30 31 | the campaign, first choices | yes, since the debrief's fix below |
| 8 | the campaign, the other branch | yes |
| 32 33 | the campaign, toward the other endings | yes |
| 5 11 21 23 24 26 27 29 32 33 | `--mission N` | yes, with the FREE MISSION list's fix below |

What broke on the way, all on a 64-bit host only (the game assumes
the console's 32-bit addresses and sizes):

- The debrief after every won mission of the campaign crashed: the menus'
  two entries were found from their 32 bits. Fixed in the port
  (`src/game/replace/dat00/menu_init.c`, `menu_link_parts`).
- Back on the FREE MISSION list, the mission's picture crashed: the
  ordering table's address is cut to 32 bits by `OTP` in Bellissima's
  `src/dat00/title_init.c`.
- The save screen crashed: `save_menu_layout` in Bellissima's
  `src/dat00/menu_select.c` steps through its windows by 0x2C, the size of
  a window on the console, not by `sizeof`.
- KEY CONFIG's stick calibration, after MODE is changed with an analog
  controller, crashed: `keycfg_calib_update` in Bellissima's
  `src/dat00/keycfg.c` stepped through `menu_tile_prims` by 4 bytes.

Bellissima fixed the last three (its #68). A first playtest on another Mac
found one more there, also fixed (its #69): the mission menu's Campaign
Data and Personal Data reached their fifth window by the console's window
size.

The game played under AddressSanitizer ([testing](testing.md)) and
Bellissima's checker for console offsets (`tools/hostlint.py`) found four
more reads that are wrong on a host. The fonts read two fields at the
console's word offsets. The rank gauge and the rank screen's bonus aircraft
name read the word before their tables, as the console does. Menu text with
`}` or `~` read a glyph's width past its font's table. All four are fixed
there (its #71 and #72), and the campaign and every mission now play under
AddressSanitizer without a report.

Missions with a landing after them wait in it, unattended, until its
approach runs out of time (the landing failed, then the debrief); `--finish`
now ends the landing too.

The three endings each play: the closing scenes in the game, the ending
movie (the movie program, with its sound), and the game program started
again for what follows. After the ending the first choices reach: the
rank, the offer to save and a new game from the opening briefing. After
the one that fails the campaign: CONTINUE, back to its last mission. After
the third: the campaign's record and the closing words, where that run
stopped. The other two endings hang on something done in the flight, which
the game records as an event, so for them a run set that record at the
mission's end (a change made for the check, not kept).

Saves: after the first mission, saved from the menu's System page; the
program quit and started again, the file loaded from the title (LOAD), and
START GAME, CONTINUE goes on to the second mission's briefing, as
saved. After an ending, the game's offer to save
writes the file the same way.

Exec restarts the game program after the intro the title replays when
left alone and after each ending, without what loading it did on the
console (`src/game/programs.c`). Compared with a fresh start, some 280 of
the program's variables still hold their old values, two of them
initialised ones (the fade of the CD streams); the game sets up what it
reads before it reads it, and nothing seen differs: the title, its demo,
what follows each ending, a new game and a loaded one play as after a
fresh start. So nothing is restored yet; the TODO stays for a
program that would need it.

Not compared with the console yet: a frame of horizontal stripes in the
change from a briefing to the menu.

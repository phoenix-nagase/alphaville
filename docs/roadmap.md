# Roadmap

Two horizons: **now** is the work under way and next, **soon** follows once
the game runs; the enhancements are sorted [by kind](#enhancements-by-kind).
Items move up as they start; each becomes an issue when it does.

## Now: the game runs, and plays as the original

"As the original" is about how the game plays, not about its code. The
game's logic stays Bellissima's; the platform under it (disc, timing,
drawing, sound, input, saves) is native, with PsyCross where it saves work
(drawing); and game code written around the console is replaced by the
port's own where that is simpler or better
([architecture](architecture.md#replacing-game-code)).

| Step | What | Done when |
|---|---|---|
| 1. Scaffold | CMake project; Bellissima and PsyCross as submodules; CI building Windows, Linux and web | PsyCross's window opens on all three in CI |
| 2. Disc | read the game's files from the player's disc image (`.bin`/`.cue`, `.iso`, `.chd`); files load at once, straight from the image, as the streams (movies, music) do since step 7 | the boot module's file list loads (done, `.chd` included) |
| 3. Compile the game | Bellissima's C built for the host against PsyCross's headers; its hand-written assembly (program start, BIOS calls) replaced by C ([architecture](architecture.md#hand-written-assembly)); the three programs (boot, game, movie player) linked into one executable; a way to replace a function or a unit of the game with the port's own | it links and reaches `main` |
| 4. Graphics | the game's primitives through PsyCross at the original 320x240; fixes where this game needs them | title screen and menus look right (done: the boot program's screens, held and faded as on the console, the title, the opening briefing, the mission menu and the aircraft selection; the fades of the boot program, the title and the flight) |
| 5. Geometry | the game's geometry through PsyCross's GTE | a mission's terrain and aircraft draw (done: the demo after the title and the first mission draw and run at the game's rate) |
| 6. Input and saves | the host's controllers and keyboard; saves as files | a mission plays start to end; progress saves (done on the web build: mission 1 to its debrief, the menu and mission 2, saved, and loaded after a restart; a scripted flight did not win the mission, so a local test build ended it as won) |
| 7. Sound and movies | sound, streamed music and the movies on the host's audio, read from the image directly rather than through an emulated drive | music, effects and the intro play (done on the web build: the sound effects, the streamed music with the game's volumes and fades, and the movies with their sound; and the movies in their 24 bits of colour; reverb is not done) |
| 8. Release 0.1 | Windows, Linux and web builds a player can run with their disc | the whole campaign completes (done: 0.1.0, released 2026-12-07 ([releases](release.md)). On macOS (64-bit, native) all 30 missions end cleanly through their debrief, rank and next briefing, the campaign plays from the opening briefing through its endings and their movies, and a save loads after a restart ([the campaign](release.md#the-campaign-checked)); a playtest by hand found the crashes a 64-bit host met fixed. A development build reaches any mission and plays the campaign unattended, on the game's own time (`--fast`), and `ctest` checks the campaign and every mission with the player's disc, also under AddressSanitizer ([testing](testing.md)). The release builds of Windows, Linux and the web are checked in CI to their window, and the web through every mission's start and from the first mission to the second with a save) |

## Enhancements, by kind

Each enhancement is of one kind, after the way Ship of Harkinian (the
Ocarina of Time port) sorts its own; the kind says what it may change and
how it starts. Each is a setting ([settings](settings.md)), so the
console's way is always a line away.

| Kind | What | Starts |
|---|---|---|
| Graphics | how the game is drawn, not what the player faces | on |
| Quality of life | controls and conveniences that leave what the player faces as it was | on |
| Fixes | the original game's own bugs, fixed (the port's own bugs are simply fixed) | off |
| Gameplay | what the player faces or can do: anything that changes the game's balance | off, the player's to turn on |
| Extras | around the game rather than in it: tools, viewers, menus to jump about | in their own menu |

**Graphics**

- **High resolution:** render at the window's resolution, with vertex
  positions kept at sub-pixel precision: an option to draw without the
  console's vertex wobble (its screen coordinates are whole pixels), the
  console's look kept for those who want it. Sub-pixel vertices done, on
  by default, `vertices=console` for the console's look
  ([architecture](architecture.md#resolution)). Textures in perspective
  done, on by default, `textures=console` for the console's sliding
  textures.
- **Widescreen:** a wider projection and the culling that goes with it.
  Done, on by default in the flight, `widescreen=off` for 4:3
  ([architecture](architecture.md#widescreen)); any window shape, up to
  48:9 and past, square and tall windows at 4:3 with bars. `hud=edges` puts the HUD's corners at
  the window's.
- **High refresh rate** (soon): the game's logic stays at its own rate;
  drawing interpolates between its frames. Planned in
  [refresh-rate](refresh-rate.md).

**Quality of life**

- **Analog throttle and yaw:** done: the game reads them from the analog
  joystick alone; the port gives them to any game controller, on the
  right stick by default (`controls.cfg`), with the rumble and controllers
  on the web.
- **Camera on the right stick**, and **holding △ to keep the camera on the
  target** (soon).

**Gameplay**

- **Draw distance** (soon): the map and the other aircraft and ground
  targets drawn further out than the console's, the fog moved back with
  them. Seeing a target from further away changes the game, so it is off
  by default.
- **Wingman orders in flight** (soon).

**Extras**

- **Level select** and **model viewer** (soon): the game has a debug menu
  and an aircraft viewer of its own to build on. (A development build
  already starts any mission: `--mission N`,
  [releases](release.md#development-builds).)

## Soon: more platforms and releases

- **Android**, then other platforms. The 64-bit build they need links and
  runs the game on macOS (Apple silicon), Linux and Windows x64
  ([architecture](architecture.md#64-bit-hosts)); macOS is built from
  source ([building](building.md)).
- **The other releases** (Europe, France, Germany, Japan), which Bellissima
  builds from the same source.

# Roadmap

Two horizons: **now** is the work under way and next, **soon** follows once
the game runs. Items move up as they start; each becomes an issue when it
does.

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
| 8. Release 0.1 | Windows, Linux and web builds a player can run with their disc | the whole campaign completes (under way: CI packages Windows, Linux and the web, and a `v*` tag drafts a release with them ([releases](release.md)); a development build starts any mission (`--mission N`), ends it as won or lost (F7, F8, `--finish`) and plays the campaign unattended (`--press`, `--script`), on the game's own time as fast as the computer can (`--fast`); `ctest` plays the campaign through its ending and every mission with the player's disc, also under AddressSanitizer, and CI runs the unit tests and Bellissima's hostlint ([testing](testing.md)); on macOS (64-bit, native) all 30 missions end cleanly through their debrief, rank and next briefing, the campaign plays unattended from the opening briefing to an ending, the three endings and their movies play (two reached with a temporary change), and a save loads after a restart ([the campaign](release.md#the-campaign-checked)); the crashes a 64-bit host met on the way and in a first playtest (the debrief, the FREE MISSION list, the save screen, KEY CONFIG, the mission menu's records) are fixed, and so are the reads outside an object AddressSanitizer and hostlint found (the fonts, the rank screen, menu text); left for 0.1: a playtest of those fixes, and the campaign on the release builds, which have so far been checked to their window in CI and, on the web, through every mission's start and from the first mission to the second with a save) |

Enhancements in this horizon, because the renderer gives them almost free:

- **High resolution:** render at the window's resolution, with vertex
  positions kept at sub-pixel precision: an option to draw without the
  console's vertex wobble (its screen coordinates are whole pixels), the
  console's look kept for those who want it.
- **Widescreen:** a wider projection and the culling that goes with it.
- **Analog throttle and yaw:** done: the game reads them from the analog
  joystick alone; the port gives them to any game controller, on the
  right stick by default (`controls.cfg`), with the rumble and controllers
  on the web.

## Soon: the game, improved

- **Android**, then other platforms. The 64-bit build they need links and
  runs the game on macOS (Apple silicon), Linux and Windows x64
  ([architecture](architecture.md#64-bit-hosts)); macOS is built from
  source ([building](building.md)).
- **High refresh rate:** the game's logic stays at its own rate; drawing
  interpolates between its frames.
- **Camera on the right stick**, and **holding △ to keep the camera on the
  target**.
- **Wingman orders in flight.**
- **Level select** and **model viewer:** the game has a debug menu and an
  aircraft viewer of its own to build on. (A development build already
  starts any mission: `--mission N`, [releases](release.md#development-builds).)
- **The other releases** (Europe, France, Germany, Japan), which Bellissima
  builds from the same source.

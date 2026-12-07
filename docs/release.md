# Releases and development builds

## What a player downloads

Each build CI makes is packaged by CPack
(`cmake/Package.cmake`) into `alphaville-<version>-<platform>`, an archive
with one folder:

| Platform | Archive | The program |
|---|---|---|
| Windows (`windows-x86`, `windows-x64`) | `.zip` | `alphaville.exe` and `SDL2.dll`, both on the static C runtime (no Visual C++ runtime to install); a window without a console |
| Linux (`linux-x86`, `linux-x64`) | `.tar.gz` | `alphaville`, which takes SDL2 and OpenGL from the system; built on Ubuntu 22.04, so it needs glibc 2.35 or newer |
| macOS (`macos-arm64`) | `.tar.gz` | `alphaville` for Apple silicon, which takes SDL2 from Homebrew; not signed |
| Web (`web`) | `.zip` | `index.html`, `alphaville.js` and `alphaville.wasm`, to serve from a web server (browsers do not run it from `file://`); no particular headers needed |

Beside the program in each: `LICENSE.txt` (Alphaville's), `README.txt`
(for players: the disc image, starting it on each platform, the controls,
where the settings and saves go; from `packaging/README.txt.in`) and
`licenses/`, the third-party licence texts: PsyCross, libchdr and what it
bundles (the LZMA SDK, miniz, zstd, dr_flac), SDL2 where it is in the
package (Windows, the web), and on the web Emscripten's runtime, musl,
libc++ and libc++abi. Those the sources carry come from the sources and the
toolchain; `packaging/licenses/` has the three that live inside a source
file or outside the bundled copy.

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

## Cutting a release

1. Merge what goes in into `main`, with CI green.
2. Tag it and push the tag: `git tag v0.1.0 && git push origin v0.1.0`.
3. The release workflow (`.github/workflows/release.yml`) builds every
   platform with the version from the tag (it calls `build.yml`) and makes
   a **draft** release of the tag with the archives attached and notes
   generated from the merged pull requests.
4. Read the draft on the releases page, edit its notes, and publish it.

A failed build makes no draft; delete the tag (`git push origin :v0.1.0`),
fix, and tag again.

## Development builds

`-DALPHAVILLE_DEVELOPMENT=ON` makes a development build: what only those
who test the port need, never in a package. It compiles `src/game/develop.c`
and the development versions of game code in `src/game/develop/<program>/`,
written as replacements ([architecture](architecture.md#replacing-game-code));
a unit replaced there and in `src/game/replace/` stops the build.

### Reaching a mission: `--mission N`

```
alphaville --mission 7
```

(on the web, the page's address with `?mission=7`) starts mission N as the
game's FREE MISSION list does, without the intro movie and the menus: the
game program starts in the movie's place, and the title's first frame
starts the mission, at the middle level, with the first aircraft line-up and
the aircraft the save has unlocked. The game then shows the mission's
briefing (Start, or ✕ through it), the take-off menu, the aircraft
selection, and flies it. N is 1 to 33 in the FREE MISSION list's order
(the game's mission number plus one); 14, 18 and 20 are not missions. The
mission's name is printed when it starts.

It is the game's own path to a mission, with the free mission flag set:
a failed mission goes back to the title's FREE MISSION screen, as from the
list.

### Ending a mission: F7, F8 and `--finish`

In the flight, F7 ends the mission as won and F8 as lost, through the
game's own end of it (`src/game/develop/dat00/flt_main.c`): won is what the
flight does when its last target falls (the phase accomplished), lost what
a mission's events do when its failures reach the mission's limit (the
phase failed, the result not ok). Only while the player flies: not in the
take-off, a pause, the replay or the landing. What follows is the game's:
the message, the replay (Start ends it), the debrief, the rank, the money
and new aircraft, the next briefing, the endings.

```
alphaville --finish won:5
```

does the same to every flight, once the player has flown it so many
seconds, pauses aside (5 when not given; `?finish=won:5` on the web). Each
end is printed with the mission's number, as `--mission` numbers it, and
the seconds since the start.

### Pressing buttons: `--press`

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

### Pictures and crashes

`--shots DIR` (`DIR:SECONDS`; every second when not given) writes the frame
shown to `DIR` as a BMP every so many seconds, named by its number and the
milliseconds since the start: to see afterwards where an unattended run
went. Not on the web, where the page is the picture.

A development build that crashes on macOS or Linux prints where before it
stops: the address, the function it was in and the stack.

Checked on the web build (headless Chrome, ✕ pressed every three seconds,
nobody flying): all 30 missions start, show their briefing, take-off menu
(wingman choice where there is one) and aircraft selection, and reach the
flight, which draws its terrain, sky, targets and instruments; left
unflown, some crash into the ground or sea (MISSION FAILED), as on the
console. None has yet been flown to its end with the port.

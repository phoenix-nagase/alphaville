# Releases and development builds

## What a player downloads

Each build CI makes is packaged by CPack
(`cmake/Package.cmake`) into `alphaville-<version>-<platform>`, an archive
with one folder:

| Platform | Archive | The program |
|---|---|---|
| Windows (`windows-x86`, `windows-x64`) | `.zip` | `alphaville.exe` and `SDL2.dll`, both on the static C runtime (no Visual C++ runtime to install); a window without a console |
| Linux (`linux-x86`, `linux-x64`) | `.tar.gz` | `alphaville`, which takes SDL2 and OpenGL from the system; built on Ubuntu 22.04, so it needs glibc 2.35 or newer |
| macOS (`macos-arm64`) | `.tar.gz` | `alphaville` for Apple silicon, which takes SDL2 from Homebrew; not signed. Made only when the build workflow is run by hand (Actions, build, Run workflow), since GitHub's Apple silicon runners are rarely free; releases do not carry it for now, and on a Mac the game is built from source (README, Building) |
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

Checked on the web build (headless Chrome, ✕ pressed every three seconds,
nobody flying): all 30 missions start, show their briefing, take-off menu
(wingman choice where there is one) and aircraft selection, and reach the
flight, which draws its terrain, sky, targets and instruments; left
unflown, some crash into the ground or sea (MISSION FAILED), as on the
console. None has yet been flown to its end with the port.

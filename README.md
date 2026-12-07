# Alphaville

A native port of *Ace Combat 2* (Namco, 1997) for modern platforms, built
from the [Bellissima](https://github.com/phoenix-nagase/bellissima)
decompilation.

This repository contains no game code, data or assets. To play, you need
your own copy of the game: Alphaville reads its files from your disc image
at run time.

**Status:** the game reads your disc image and runs into its missions:
the boot program loads its files (at once, straight from the image), the
movie player shows the intro with its sound (Start, the Enter key, passes
it), and the game program
draws the title, the demo that follows it, the opening briefing, the
mission menu, the mission briefing, the aircraft selection and the flight
itself, with its terrain, aircraft and instruments, and with its music and
sound effects. It plays with the keyboard or a game controller
([Controls](#controls)) and saves to files ([Saves](#saves)). See
the [roadmap](docs/roadmap.md) and the [architecture](docs/architecture.md).

## Goals

1. Play the original game, as it played, on Windows, Linux, the web and
   Android, then more platforms.
2. Then improve it where the hardware held it back: resolution, aspect
   ratio, frame rate, controls.

Alphaville is a port, not an emulator. The game's logic is Bellissima's C,
which still builds byte-identical to the retail game there. The platform
under it is native: the disc's files, timing, drawing, sound, input and
saves are the host's, with PsyCross where it saves work (drawing). Where
the game's own code is written around the console, as its file loading is
around a CD drive, Alphaville replaces that code with its own: the game
plays as the original, and its code is free to change.

## Building

Most players want a [release](#playing) instead. To build it yourself:

1. **Install the tools.** CMake 3.20 or newer, a C and C++ compiler, Git
   and SDL2:

   | Platform | Install |
   |---|---|
   | macOS | the Command Line Tools (`xcode-select --install`), then [Homebrew](https://brew.sh) and `brew install cmake sdl2` |
   | Debian, Ubuntu | `sudo apt install build-essential cmake git libsdl2-dev` |
   | Linux, 32-bit build | as above, then `sudo dpkg --add-architecture i386 && sudo apt update` and `sudo apt install gcc-multilib g++-multilib libsdl2-dev:i386` |
   | Windows | Visual Studio with "Desktop development with C++", Git, and [vcpkg](https://vcpkg.io) with `vcpkg install sdl2:x64-windows` (or `sdl2:x86-windows` for 32-bit) |
   | Web | [Emscripten](https://emscripten.org/docs/getting_started/downloads.html), activated in the shell (`source emsdk_env.sh`); it brings its own SDL2 |

2. **Get the source** with its submodules (not recursively: Bellissima's
   own are not needed):

   ```
   git clone https://github.com/phoenix-nagase/alphaville.git
   cd alphaville
   git submodule update --init
   ```

3. **Build** in the `alphaville` folder:

   | Platform | Build | The program |
   |---|---|---|
   | macOS, Linux | `cmake -S . -B build && cmake --build build -j` | `build/alphaville` |
   | Linux, 32-bit | `cmake -S . -B build -DALPHAVILLE_M32=ON && cmake --build build -j` | `build/alphaville` |
   | Windows | `cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows`, then `cmake --build build --config Release` (`-A Win32` and `x86-windows` for 32-bit) | `build\Release\alphaville.exe` |
   | Web | `emcmake cmake -S . -B build-web && cmake --build build-web -j` | `build-web/alphaville.html` with its `.js` and `.wasm`: `python3 -m http.server` in `build-web`, then `http://localhost:8000/alphaville.html` |

   A build is a release build unless `CMAKE_BUILD_TYPE` says otherwise.

4. **Run it** with your disc image the first time (see [Playing](#playing)
   for what image it takes):

   ```
   build/alphaville --disc "path/to/Ace Combat 2 (USA).cue"
   ```

   After that, `build/alphaville` is enough. `--frames N` instead clears
   the window for N frames and stops, without the game or a disc: a check
   that the build opens a window.

5. **Update** later with `git pull`, `git submodule update --init`, and the
   build command again.

Every build links and runs the game, 32-bit (Linux with `-DALPHAVILLE_M32=ON`,
Windows Win32, the web) and 64-bit (Linux and Windows x64, macOS) alike
([docs/architecture.md](docs/architecture.md#64-bit-hosts)); macOS is
tested on Apple silicon. `-DALPHAVILLE_DEVELOPMENT=ON` makes a development
build, which can start any mission (`build/alphaville --mission N`, 1 to
33 in the order of the game's FREE MISSION list), end one as won or lost
(F7, F8, `--finish`) and play the campaign unattended (`--press`,
`--script`); `cpack`, in the build folder, makes the archive a player
downloads. See [Releases and development builds](docs/release.md).

## Playing

From release 0.1, downloads are on the [releases page](https://github.com/phoenix-nagase/alphaville/releases):
an archive for Windows and Linux (32- and 64-bit), macOS (Apple silicon)
and the web, each with a `README.txt` that says how to start it. The Linux
builds take SDL2 and OpenGL from the system (on Debian and Ubuntu,
`libsdl2-2.0-0`, or for the 32-bit build `libsdl2-2.0-0:i386`, `libgl1:i386`
and `libgl1-mesa-dri:i386`, the i386 architecture added), and need glibc
2.35 or newer. The macOS build takes SDL2 from Homebrew (`brew install
sdl2`). The web build is a page to serve from a web server, not to open
from the disk: `python3 -m http.server` in its folder, then
`http://localhost:8000/`.

You need your own *Ace Combat 2* disc, the USA release (SLUS-00404), as a
disc image: a `.cue` with its `.bin`, a `.bin` alone, an `.iso`, or a CHD
image (`.chd`, MAME's compressed format, as `chdman createcd` makes it). A
dump made with a tool such as the ones emulators recommend gives a `.cue` and
a `.bin`; keep them in the same folder.

Start Alphaville with the image once:

```
alphaville --disc "path/to/Ace Combat 2 (USA).cue"
```

or, on Windows, drop the image on `alphaville.exe`.

It is remembered for the next runs, in `alphaville.cfg` in your settings
folder (`~/.local/share/Alphaville/` on Linux, `%APPDATA%\Alphaville\` on
Windows, `~/Library/Application Support/Alphaville/` on macOS); `--disc`
again replaces it. An image that is not Ace Combat 2 (USA), another release
included, is refused with the reason.

On the web, the page asks for the image: choose the `.cue` and the `.bin`
together, or the `.bin`, `.iso` or `.chd`. The browser reads it from your disk into
its memory; nothing is uploaded.

### Controls

The keyboard, or a game controller (any SDL knows: Xbox, PlayStation,
Switch and most others; on the web, any the browser knows), is the
console's controller. Both work at once: the game sees an analog pad,
flown with the left stick, while the game controller is the one played
with (it was used last, or was just connected), and a digital pad while
the keyboard is. A controller can be connected and disconnected while
the game runs. The game's own controls are chosen in OPTION, KEY CONFIG;
with its defaults:

| Controller | Keyboard | Game controller | In flight | In menus |
|---|---|---|---|---|
| direction pad | arrow keys | d-pad (left stick when digital) | pitch and roll (up: nose down) | move |
| R1 / L1 | W / S | right / left shoulder | throttle up / down | |
| L2 / R2 | A / D | left / right trigger | yaw (expert controls) | |
| ✕ | K, Space | A (bottom) | machine gun | choose |
| ○ | L | B (right) | missile | |
| △ | I | Y (top) | next target | back |
| □ | J | X (left) | map | |
| Select | V | Back | view | |
| Start | Enter, Escape | Start | pause | start |
| | | right stick up / down | throttle, analog: more / less thrust, at rest the cruising speed | |
| | | right stick left / right | yaw, analog (expert controls) | |

The game reads an analog throttle and rudder only from an analog
joystick; the port gives them to any game controller, on the right stick,
while it is moved (the shoulder buttons and triggers still work at rest).
The controller rumbles with the game's vibration (on in KEY CONFIG, which
has it as VIBRATION), in the browser too where it can.

Yaw is in the game's EXPERT controls only: in NOVICE, the game's default,
L2, R2 and the right stick's yaw do nothing. Choose EXPERT in OPTION, KEY
CONFIG, MODE. After MODE is changed with a game
controller, the game asks to calibrate its sticks, as it did for an analog
controller: move both to the top, the bottom, the left and the right,
release them, and press Start.

Hold △ and press Start or ✕ to pass the opening briefing, as on the
console.

The keys and controller inputs are set in `controls.cfg`, in the same
folder as `alphaville.cfg`; it is written with these defaults the first
time Alphaville runs, and says how to change them: `throttle` and `yaw`
take the controller's axes (`throttle = righttrigger, -lefttrigger` puts
the throttle on the triggers; move `pad.l2` and `pad.r2` then), `rumble =
off` stops the rumble, and `mode = digital` or `analog` fixes the kind of
controller the game sees. Delete it to have the defaults back.

### Saves

The game saves as on the console, to its memory card, which is a folder
here: `card1` in the same folder as `alphaville.cfg`, with the save in
it (`BASLUS-00404ACECMBT2`, the game's file on the card, as the game wrote
it). On the web the save is kept in the browser's storage for the page.

Sound plays through SDL's audio on every platform. In a browser it starts
with the page's first click or key press, which choosing the image is.

## License

Alphaville's own code is under the [MIT License](LICENSE). It covers none
of the game: *Ace Combat 2* and its code, data and assets belong to their
owners, and you need your own copy to play.

## Acknowledgements

Built on [Bellissima](https://github.com/phoenix-nagase/bellissima),
[PsyCross](https://github.com/OpenDriver2/PsyCross), [SDL](https://libsdl.org/)
and [libchdr](https://github.com/rtissera/libchdr).

# Alphaville

A native port of *Ace Combat 2* (Namco, 1997) for modern platforms, built
from the [Bellissima](https://github.com/phoenix-nagase/bellissima)
decompilation.

This repository contains no game code, data or assets. To play, you need
your own copy of the game: Alphaville reads its files from your disc image
at run time.

**Status:** the game's C compiles and links (in the 32-bit builds) and its
boot program starts, then stops where it looks for its files on the disc,
which the port does not read yet. See the [roadmap](docs/roadmap.md) and the
[architecture](docs/architecture.md).

## Goals

1. Play the original game, unchanged, on Windows, Linux, the web and
   Android, then more platforms.
2. Then improve it where the hardware held it back: resolution, aspect
   ratio, frame rate, controls.

The game's code comes from Bellissima, whose C still builds byte-identical
to the retail game. Alphaville supplies what the PlayStation did: graphics,
sound, the CD drive, controllers, memory cards and the console's libraries.

## Building

Clone, then fetch the submodules (not recursively: Bellissima's own are not
needed):

```
git clone https://github.com/phoenix-nagase/alphaville.git
cd alphaville
git submodule update --init
```

You need CMake 3.20 or newer, a
C and C++ compiler and SDL2:

| Platform | SDL2 | Build |
|---|---|---|
| Linux | `apt install libsdl2-dev` | `cmake -S . -B build && cmake --build build` |
| Linux, 32-bit | `dpkg --add-architecture i386`, then `apt install gcc-multilib g++-multilib libsdl2-dev:i386` | add `-DALPHAVILLE_M32=ON` |
| Windows | `vcpkg install sdl2:x86-windows` | `cmake -S . -B build -A Win32 -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x86-windows`, then `cmake --build build --config Release` |
| macOS | `brew install sdl2` | as Linux |
| Web | [Emscripten](https://emscripten.org/) brings its own | `emcmake cmake -S . -B build-web && cmake --build build-web` |

The game's C assumes 32-bit pointers, so the 32-bit builds (Linux with
`-DALPHAVILLE_M32=ON`, Windows Win32, the web) are the ones that link it; a
64-bit build compiles it, and is the window alone. `build/alphaville` opens
a window and starts the game; `--frames N` instead clears the window for N
frames and stops, without the game.

Native builds have no sound yet: PsyCross's OpenAL
backend is replaced by a silent one, since OpenAL Soft is LGPL.

## License

Alphaville's own code is under the [MIT License](LICENSE). It covers none
of the game: *Ace Combat 2* and its code, data and assets belong to their
owners, and you need your own copy to play.

## Acknowledgements

Built on [Bellissima](https://github.com/phoenix-nagase/bellissima),
[PsyCross](https://github.com/OpenDriver2/PsyCross) and [SDL](https://libsdl.org/).

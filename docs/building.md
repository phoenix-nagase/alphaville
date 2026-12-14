# Building

How to build Alphaville from source on each platform. Players can download
a build instead ([README](../README.md#playing)).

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

4. **Run it** with your disc image the first time (the [README](../README.md#playing)
   says what image it takes):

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
([architecture](architecture.md#64-bit-hosts)); macOS is
tested on Apple silicon. `-DALPHAVILLE_DEVELOPMENT=ON` makes a development
build, which can start any mission (`build/alphaville --mission N`, 1 to
33 in the order of the game's FREE MISSION list), end one as won or lost
(F7, F8, `--finish`), play the campaign unattended (`--press`,
`--script`, with a game controller of its own), log the game's state and
the camera (`--log`), run as fast as the computer can (`--fast`), and has the tests
([testing](testing.md)); `cpack`, in the build folder, makes the archive a
player downloads. See [Releases and development builds](release.md).

`-DALPHAVILLE_GLES=ON` makes the build draw with OpenGL ES 3.0, as Android
does, instead of OpenGL 3.3: on Linux through the system's ES libraries
(`sudo apt install libgles-dev libegl-dev`), on macOS through ANGLE from the
Android SDK, on the web with WebGL 2. It is
for testing the Android renderer on a desktop ([Android](android.md#drawing-opengl-es-30)).

The game is compiled for all six of its releases
([architecture](architecture.md#every-release-in-one-binary));
`-DALPHAVILLE_RELEASES=usa` (or a list, `usa;eur`, of `usa`, `eur`, `fra`,
`ger`, `jpn` and `jpn1`) builds fewer, faster, and refuses the others'
discs.

## Android

The APK is built by Gradle from `android/`, its native libraries by this
repository's CMake through the NDK ([Android](android.md)). It needs:

- a JDK 17 and Gradle 8.9 or newer (or Android Studio, which has both);
- the Android SDK with the packages `platforms;android-35`,
  `build-tools;35.0.0`, `ndk;27.2.12479018` and `cmake;3.22.1`
  (`sdkmanager "platforms;android-35" "build-tools;35.0.0" "ndk;27.2.12479018" "cmake;3.22.1"`),
  `ANDROID_HOME` set to it;
- SDL2's source, which desktop builds do not fetch:
  `git -c submodule.extern/SDL.update=checkout submodule update --init extern/SDL`.

Then, in `android/`:

```
gradle assembleDebug
```

makes `app/build/outputs/apk/debug/app-debug.apk` for `arm64-v8a` and
`x86_64`; `adb install app/build/outputs/apk/debug/app-debug.apk` installs
it on a device or an emulator. Android Studio opens `android/` as a
project. The native libraries alone, without Gradle, build with the NDK's
CMake toolchain:

```
cmake -S . -B build-android -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_HOME/ndk/27.2.12479018/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-26 -DCMAKE_BUILD_TYPE=Release
cmake --build build-android --target main alphaville SDL2
```


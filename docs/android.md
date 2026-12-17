# Android

Alphaville on Android phones, tablets and handhelds: the same game as on a
desktop, built by the same CMake into native libraries, with a small Java
front around SDL2's own Android activity. This page is the plan, with what
is done and what is left. Building the APK is in
[building](building.md#android); the package in [releases](release.md).

## The project

`android/` is a Gradle project with one application module, `app/`. Its
native code is the repository's own `CMakeLists.txt`, which Gradle runs
through the NDK's CMake for two ABIs: `arm64-v8a`, which every current
phone, tablet and handheld runs, and `x86_64`, which the emulator on a PC
runs. 32-bit ARM is left out: Android devices sold in the last years are
64-bit, and the game's 32-bit addresses are already handled on 64-bit hosts
([architecture](architecture.md#64-bit-hosts)).

SDL2 comes from its source, the release the desktops use (2.32.10), as the
submodule `extern/SDL`. Desktop builds take SDL2 from the system or vcpkg,
so the submodule is not fetched with the others (`update = none` in
`.gitmodules`); the Android build fetches it with
`git -c submodule.extern/SDL.update=checkout submodule update --init extern/SDL`.
Its Java activity (`SDLActivity`) is compiled from that source too, so the
Java and the native library are always the same release.

The APK holds three native libraries:

- `libSDL2.so`, SDL itself;
- `libmain.so`, a loader (`src/platform/android_loader.c`), which SDL's
  activity starts;
- `libalphaville.so`, the game, the port and PsyCross, which the loader
  loads.

The loader exists for the game's addresses. The game keeps some addresses
in 32-bit words, which `alphaville_ptr32` gets back from their low 32 bits;
that is unambiguous only while the low 32 bits of the arena (the library's
own data, the primitives and the copy of the console's memory) do not fall
among the console's main memory's, 0x80000000 to 0x80200000. A desktop
build links the program at a fixed address for that; an Android library is
loaded wherever the system chooses. So the loader reserves address space of
the library's size, checks the reservation's low 32 bits, tries again
elsewhere if they clash, and loads the library into the reservation
(`android_dlopen_ext` with `ANDROID_DLEXT_RESERVED_ADDRESS`). The game
still checks at start, as on every host, and stops with a message rather
than run with ambiguous addresses. On Android the arena is the library's
writable segments, found with `dl_iterate_phdr` (`src/game/memory.c`).

## Drawing: OpenGL ES 3.0

PsyCross draws with OpenGL 3.3 on a desktop and OpenGL ES 3.0 on Android,
from the same code: the shaders are written once, with a header for each
(`#version 140` or `#version 300 es`), and the few calls ES lacks have
their ES form beside them. What differs:

- the mipmapped copies (the textures the GPU filters for distant
  ground) are given their storage with `glTexStorage3D`, every level at
  once: some ES drivers refuse the smaller levels of an array texture of
  many layers asked for one by one, which left the farthest ground black
  or showing static; where a driver still refuses, the copies get fewer
  layers, or none and the far ground is the nearest texel, and the log
  says so;
- the mipmapped copies are uploaded only into a texture the GPU is done
  drawing from (a ring of three, each fenced after the frames drawn from
  it): an Adreno 740's driver (OpenGL ES 3.2 V@0676.53) lost uploads into
  the texture while frames still to be drawn read it, the first level of a
  copy, with no error, and the far sea showed as squares of the
  background's colour; read back from the GPU, 690 of 764 copies were so
  in a flight uploaded that way, and none of 2,420 through the ring
  ([draw distance](draw-distance.md#the-meshes-mipmapped-copies));
- reading the screen back (pictures, the frame report) is a plain
  `glReadPixels`, without pixel buffers;
- the frame report's GPU times use `GL_EXT_disjoint_timer_query` where the
  driver has it, and are left out where not.

Beyond those, the drawing keeps to what OpenGL 3.3 and ES 3.0 both
promise rather than to what some drivers do, with no code for one GPU or
driver: every texture and target is cleared when it is made, the far
copies too, since a desktop driver mostly gives zeroed memory and a
phone's whatever it held; the ES shaders ask for full precision for
their textures, which ES otherwise reads at as few as 8 bits; and VRAM's
bytes, read as a palette's index, are rounded to whole ones, so that they
come out right at any precision; VRAM is read by whole words
(`texelFetch`), not at places a driver rounds. The mipmapped copies are
`GL_RGBA8`, the one format every driver stores and filters alike, and
the fragment shader takes its derivatives (which mipmap level a pixel
needs) before anything is discarded, where ES defines them
([draw distance](draw-distance.md#the-meshes-mipmapped-copies)): a
phone's driver drew the far ground's textures warped or as static with
either otherwise.

Any desktop build can draw the Android way: `-DALPHAVILLE_GLES=ON` makes a
Linux build draw with OpenGL ES 3.0 (through EGL or GLX's ES profile), and
a web build with WebGL 2. CI's OpenGL ES 3.0 job builds the development
build so on Linux and runs its tests with Mesa's software ES 3, where
`mesh-gpu` draws its pictures and must not be skipped. The same build on a
desktop is how a renderer change is tested for Android without a device.

On macOS the same option draws through ANGLE, Google's OpenGL ES over the
Mac's own GPU, from the copy the Android SDK's emulator carries
(`emulator/lib64/gles_angle`), with the Khronos headers from the NDK's
sysroot; both are found in the SDK's usual place, `~/Library/Android/sdk`
(else `-DANGLE_DIR=` and `-DGLES_INCLUDE_DIR=`):

```
cmake -S . -B build-gles -DALPHAVILLE_DEVELOPMENT=ON -DALPHAVILLE_GLES=ON
cmake --build build-gles
```

The build copies ANGLE's two libraries into its folder (`angle/`), named
for its rpath (the emulator's copies name themselves `./`, found only from
the folder a program starts in), and PsyCross tells SDL to load its EGL
from there, so the game and ctest run as any build does. The log names the
renderer: `ANGLE (Apple, ...)`, `OpenGL ES 3.0.0`.

SwiftShader is stricter than Mesa in places: it refused the far copies'
smaller levels asked for one by one, which Mesa took. Two kinds of
`mesh-gpu`'s checks fail on both libraries without a fault of the
renderer's: those of the white triangle read from the window (its
picture as macOS scales the hidden window), and with SwiftShader, whose
arithmetic differs in the last bits, two bounds on sharp 2D at 4.5 times
(5 of 255 off, 3 allowed). The far copies give the desktop's numbers on
both, and sharp 2D with ANGLE.

Antialiasing (the `msaa` setting) is multisampling, which every ES 3.0
GPU has; on a phone four samples at the screen's size cost more than on a
desktop, and `edges = console` turns it off.

## The disc

Android gives an application no path to the player's files: they are
chosen through the system's document picker (the Storage Access Framework)
and read through the content URIs it returns. The first screen
(`DiscActivity`) has the player choose the image once, with the picker set
to take several files: a `.cue` together with its `.bin`, or a `.bin`,
`.iso` or `.chd` alone. It keeps the permission to read them for good
(`takePersistableUriPermission`) and remembers the URIs, so later starts go
straight to the game.

The game (`GameActivity`) opens each file as a file descriptor and passes
them on the command line: `--disc NAME` names the file to open (the cue
sheet if there is one) and `--disc-fd NAME=FD` gives each file's
descriptor under its name. PsyCross opens the image's files through a
function the host gives it (`PsyX_CDFS_SetOpener`), which on Android maps a
name to its descriptor (`src/platform/android.c`): the cue sheet's `FILE`
line names the `.bin` as the player's files do, so the pair is found as on
a desktop. Nothing is copied: the image is read where it is.

An image the game refuses (another game, another release, a `.cue` without
its `.bin`) ends the game with its reason, which the first screen shows
with a request to choose again; the remembered image is forgotten.

## Settings, saves and the log

`alphaville.cfg`, `controls.cfg`, the memory cards and `Alphaville.log` are
in the application's own folder on the shared storage,
`Android/data/io.github.phoenix_nagase.alphaville/files/`, which needs no
permission and can be reached from a computer over USB to edit the
settings or copy the saves. A newer APK installs over an older one and keeps
it (see [Packaging](#packaging)). Uninstalling the app removes it, unless
the uninstall's own question to keep the app's data is answered yes
(`hasFragileUserData`, Android 10 and newer). The cards are
written as on a desktop: a new file, then renamed over the old one.

When the game stops unexpectedly, the first screen offers the log's last
part to send (Android's share sheet: a mail, a message, a note).

## Controls

A game controller is the way to play: SDL maps Android's controllers
(Xbox, PlayStation, Switch Pro, the handhelds' built-in ones) as on a
desktop, `controls.cfg` included, and a keyboard works as on a desktop.
The game's vibration goes to the controller through SDL, as on a desktop.

SDL's Java side lists a controller's axes in the order X, Y, RX, RY, Z,
RZ, the triggers' after, and its mapping takes the first four for the
sticks. A built-in controller whose triggers are RX and RY (or which has
one stick axis fewer) has a trigger on a stick's axis, resting at its
end: the stick rests all the way over, which KEY CONFIG's calibration
shows. The port moves such a stick to the axes that rest in the middle,
or reads it from its end ([controls](controls.md#the-sticks-at-rest)),
and the log says what the controller gave (`pad:` lines), the lines to
send for a controller that is still wrong.

Without a controller, the touch controls are the way to play: a stick
and the controller's buttons, the port's own shapes drawn over the game,
shown while no controller is connected and hidden as soon as one is
([controls](controls.md#touch)); `touch = always` keeps them with a
controller too. Their place, size and opacity are settings
(`touchlayout`, `touchsize`, `touchopacity`), in the settings menu,
which their small button at the top opens.

The settings menu is reached from a controller alone: the guide button
where the system leaves it to the game, back and start (Select and Start)
held together half a second, or the system's Back. The directional pad
moves about it, A chooses and B closes it.

## The lifecycle

The game runs in a process of its own (`android:process=":game"`), which
ends with it: the game's C keeps its state in its own memory, and a second
run in the same process would find it as the first left it. The first
screen's process stays, to show why the game ended.

When the game goes to the background (the home button, a call), SDL pauses
its thread at the next event pump and stops its audio, and PsyCross stops
counting vblanks, so the game does not run on behind the player's back;
back in the foreground, all three resume where they were. On Android the
GL context usually survives this (SDL keeps it, and recreates only the
surface). A device that loses it anyway (rare on current Android) has SDL
make another as the game comes back (`SDL_RENDER_DEVICE_RESET`), and
PsyCross makes every object of the old one again in it: its textures (the
video memory's, uploaded again from its copy on the CPU, the colour
table, the far ground's copies), its shaders,
framebuffers, render targets and buffers, and its timer queries; the
overlay makes Dear ImGui's again, and the movies' pictures are made again
at their next frame. The game's state is untouched; what the GPU had drawn
into the video memory and not yet copied back is drawn again by the next
frame.

To try it on a device or the emulator, `adb shell setprop
debug.alphaville.losecontext 1` has the game delete its context while it
is in the background, as such a device does; back in the foreground the log
says `the GL context made again (1), every object with it`, and the game
goes on as it was. `adb shell setprop debug.alphaville.losecontext 0`
turns it off; `tests/android_context.py` does all of it (see Testing). A
development build's `--script` loses it on a desktop
(`SECONDS context lose`), which the `context` test does twice in a
flight.

The back button and the back gesture open and close the port's settings
menu, as F1 and Escape do on a desktop, rather than ending the game: SDL
is asked to keep Back (`SDL_HINT_ANDROID_TRAP_BACK_BUTTON`), and
`GameActivity` gives it to the game as the system's Back
(`SDL_SCANCODE_AC_BACK`) and never finishes on it (`dispatchKeyEvent`,
and `onBackPressed` for a Back the system sends as a call). A handheld's
back button is often a key of its built-in controller, which SDL's
activity would give the game as the controller's back button, the game's
Select: `GameActivity` takes Back from a controller that has a Select of
its own (`KEYCODE_BUTTON_SELECT`) as the system's, and leaves Back as the
Select of a controller without one. The game has no quit of its own (on a
desktop the window is closed); on Android it is closed from the recent
apps, as other games are.

## The display

The game is full screen and immersive (no status or navigation bar), in
landscape either way up. GameActivity asks for the display's fastest
refresh rate at its size (90 or 120 Hz where the display has them), and
the game's display rate follows it as on a desktop
([refresh rate](refresh-rate.md)).

## Packaging

CI builds a debug APK for both ABIs on every push (the Android job) and
uploads it as the artifact `alphaville-android`. It installs with
`adb install` or from a file manager after allowing unknown sources.

Every build is signed with the repository's own debug key,
`android/debug.keystore` (password `android`, alias `androiddebugkey`), so
each APK is an update of the last: Android installs it over the one there,
the app's folder kept, which it refuses for an APK signed with another
key. The key is public on purpose: it says only that a build came from
this repository's source. APKs before 0.7 were signed with a key of their
CI run's own; going from one of those to a newer APK needs one more
uninstall, after copying the app's folder off the device to put it back.
There is no store listing. The APK contains no game data: the
disc image is chosen on the device.

## Testing

CI's Android smoke test (`tests/android_smoke.py`) runs the debug APK on an
x86_64 emulator without a disc: the first screen must ask for the image
and not start the game; then, with an image that is not the game's
remembered as chosen (a cue sheet and its `.bin` in the app's own folder),
the game must start in its process, open both through its descriptors,
refuse the image by its volume's name in its log, end, and the first screen
must say why. The first screen writes what it shows to the log
(`first screen: ...`), which the test reads where uiautomator's dump of a
slow emulator's screen comes back empty; it keeps the screen on and
unlocked, since Android gives the first screen the game's result only once
it is in the foreground again, and brings it to the front if it has not
said why after half its wait (three minutes).

Runs with the disc are local only. On an emulator or a device with
developer options, after `adb push`ing the image to `Download/` and choosing
it in the first screen, the game's log is read with
`adb logcat -s alphaville PsyX` or from the app's folder.

A development build's switches reach the game from adb. Gradle builds one
with `-PalphavilleDevelopment` (`ALPHAVILLE_DEVELOPMENT`); a debuggable
APK's first screen passes the launch's `args` extra on to the game after
`--disc`:

```bash
adb shell am start -n io.github.phoenix_nagase.alphaville/.DiscActivity --es args "'--mission 15 --fly --quit 40 --script /storage/emulated/0/Android/data/io.github.phoenix_nagase.alphaville/files/dive.txt'"
```

The log says `switches from the intent: ...`. The game runs in its own
process (`io.github.phoenix_nagase.alphaville:game`), which ends with
`--quit`; the first screen then says the game stopped unexpectedly. What a
development build writes to its standard output (`--log`'s reports, the end
of a flight's counts) goes nowhere on Android; PsyCross's own lines are in
the log. `--shots` is not there.

`tests/android_context.py APK CUE` tests the context lost in the
background with the disc: it copies the image into the app's own folder
(a debug APK), has the first screen remember it, sets
`debug.alphaville.losecontext`, starts the game, and twice goes home and
comes back from the launcher. The log must say each context deleted and
made again, by PsyCross and the platform, and the game must still run with
no crash. Then the system's Back twice (`input keyevent KEYCODE_BACK`, as
the gesture sends it): the log must say the settings menu opened and closed,
and the game must still run. The app's data, the image with it, is cleared
at the end.

## What is left

- testing on devices: the refresh rates above 60 Hz, controllers (the
  sticks' axes of more handhelds, the back button of each),
  performance with antialiasing at the screen's size.

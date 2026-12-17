# Alphaville

A native port of *Ace Combat 2* (Namco, 1997) for Windows, Linux, macOS
and the web, built from the [Bellissima](https://github.com/phoenix-nagase/bellissima)
decompilation.

Alphaville is a port, not an emulator: the game's own C, compiled for your
computer, with its drawing, sound, controls and saves done natively. The
whole game plays, from the intro to the campaign's endings.

This repository contains no game code, data or assets. To play, you need
your own copy of the game: Alphaville reads its files from your disc image.

## Playing

You need your own *Ace Combat 2* disc as a disc image: a `.cue` with its
`.bin`, a `.bin` alone, an `.iso`, or a CHD image (`.chd`, as `chdman
createcd` makes it). Any of its six releases plays, each as it is, in its
own language and at its own rate:

| Release | Disc |
|---|---|
| USA | SLUS-00404 |
| Europe (English) | SCES-00699 |
| France | SCES-00901 |
| Germany | SCES-00902 |
| Japan | SLPS-00830 |
| Japan, Rev 1 | SLPS-00830 (Rev 1) |

The disc says which it is; there is nothing to choose. A dump made with the tools
emulators recommend gives a `.cue` and a `.bin`; keep them in the same
folder.

Builds for Windows, Linux and the web are on the
[releases page](https://github.com/phoenix-nagase/alphaville/releases), each
with a `README.txt` that says how to start it and what it needs; on other
systems, [build it](#building).

Start Alphaville with the image once:

```
alphaville --disc "path/to/Ace Combat 2 (USA).cue"
```

or, on Windows, drop the image on `alphaville.exe`. The image is remembered
for the next runs; `--disc` again replaces it. In the web build, the page
asks for the image, which the browser reads from your disk without
uploading it.

The keyboard and any game controller SDL knows (Xbox, PlayStation, Switch
and most others) play as the console's controller. The right stick looks
around, R3 looks back, and △ held turns the view to the target; the
triggers are the throttle. On a touch screen without a controller, a
stick and the controller's buttons are drawn over the game.
[docs/controls.md](docs/controls.md) has the keys and buttons, the
presets (the original controls among them), the touch controls and how to
change them.

Settings and saves are kept in a folder of their own:

| System | Folder |
|---|---|
| Windows | `%APPDATA%\Alphaville\` |
| Linux | `~/.local/share/Alphaville/` |
| macOS | `~/Library/Application Support/Alphaville/` |
| Web | the browser's storage for the page |

In it, `alphaville.cfg` holds the disc image's path and the settings
([docs/settings.md](docs/settings.md)), `controls.cfg` the keys and
controller inputs, and `card1` the memory card, with the game's save in it.
The settings can be changed during play too: F1 opens a settings menu (on
a controller, the guide button or Select and Start held together; on
Android, the back button too), and the number row changes one each ([docs/settings.md](docs/settings.md#changed-during-play)).
The menu's first row is the preset: `modern`, the port's recommended
settings and a new install's, or `console`, the PlayStation's picture and
behaviour ([docs/settings.md](docs/settings.md)).
The menu's Extras start any mission from the title, and open the game's
model viewer ([docs/extras.md](docs/extras.md)).
The [Cheats tab](docs/cheats.md) has seven switches for the current session
and a save editor at the title screen. It backs up the save before writing.

Alphaville writes what goes wrong to `Alphaville.log` in the same folder,
and where it was if it crashes. Attach that file to an
[issue](https://github.com/phoenix-nagase/alphaville/issues) when you
report a problem. On a slow GPU (an older phone or tablet), the setting
`resolution` draws the screen at 75, 50 or 25 percent of the window, or at
the PlayStation's own, and scales it up. If a setting makes the game slow, start it with
`--frame-report 5`: every five seconds the log has a line of what the
frames cost and the settings they were drawn with
([docs/release.md](docs/release.md#what-the-frames-cost-from-a-player---frame-report)).

## Building

With CMake 3.20 or newer, a C and C++ compiler, Git and SDL2:

```
git clone https://github.com/phoenix-nagase/alphaville.git
cd alphaville
git submodule update --init
cmake -S . -B build && cmake --build build -j
```

[docs/building.md](docs/building.md) has each platform's tools and
commands (Windows, 32-bit Linux, the web) and the development build.

## Documentation

- [Building](docs/building.md): each platform, step by step.
- [Controls](docs/controls.md): the keys and buttons, and `controls.cfg`.
- [Settings](docs/settings.md): `alphaville.cfg`.
- [Extras](docs/extras.md): the level select and the model viewer.
- [Cheats and save editor](docs/cheats.md)
- [Architecture](docs/architecture.md): how the game's C runs on a host.
- [Android](docs/android.md): the APK, and what is left to do.
- [Releases and development builds](docs/release.md): the packages, and
  the development build's switches for testing.
- [Testing](docs/testing.md): the tests, with your disc and without.
- [Roadmap](docs/roadmap.md): what each release holds.
- [High refresh rate](docs/refresh-rate.md), [native 3D](docs/native-3d.md),
  [draw distance](docs/draw-distance.md) and [2D filters](docs/filters.md):
  how each works.

## License

Alphaville's own code is under the [MIT License](LICENSE). It covers none
of the game: *Ace Combat 2* and its code, data and assets belong to their
owners, and you need your own copy to play.

## Acknowledgements

Built on [Bellissima](https://github.com/phoenix-nagase/bellissima),
[PsyCross](https://github.com/OpenDriver2/PsyCross), [SDL](https://libsdl.org/),
[libchdr](https://github.com/rtissera/libchdr) and
[cgltf](https://github.com/jkuhlmann/cgltf).

# Alphaville

A native port of *Ace Combat 2* (Namco, 1997) for modern platforms, built
from the [Bellissima](https://github.com/phoenix-nagase/bellissima)
decompilation.

This repository contains no game code, data or assets. To play, you need
your own copy of the game: Alphaville reads its files from your disc image
at run time.

**Status:** planning. Nothing runs yet. See the [roadmap](docs/roadmap.md)
and the [architecture](docs/architecture.md).

## Goals

1. Play the original game, unchanged, on Windows, Linux, the web and
   Android, then more platforms.
2. Then improve it where the hardware held it back: resolution, aspect
   ratio, frame rate, controls.

The game's code comes from Bellissima, whose C still builds byte-identical
to the retail game. Alphaville supplies what the PlayStation did: graphics,
sound, the CD drive, controllers, memory cards and the console's libraries.

## License

Alphaville's own code is under the [MIT License](LICENSE). It covers none
of the game: *Ace Combat 2* and its code, data and assets belong to their
owners, and you need your own copy to play.

## Acknowledgements

Built on [Bellissima](https://github.com/phoenix-nagase/bellissima),
[PsyCross](https://github.com/OpenDriver2/PsyCross) and [SDL](https://libsdl.org/).

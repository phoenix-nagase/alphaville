# Architecture

Alphaville follows the path other decompilations took to native ports (the
*Super Mario 64* port, Ship of Harkinian, REDRIVER2 for *Driver 2*): the
game's own C compiled for the host, rather than an emulator or a recompiled
binary.

It is a port, not an emulator in pieces. The game's logic is kept. The
platform under it is native: the disc's files, timing, drawing, sound,
input and saves are done the host's way, with PsyCross (Sony's SDK on SDL
and OpenGL) where it saves work, which is drawing above all. Game code
changes where that is simpler or better than imitating the console for it
([Replacing game code](#replacing-game-code)). What stays unchanged is how
the game plays, not its code.

The first way through imitated the console to run the game's C as it is
(the drive's commands, the pad driver's buffers, the BIOS's events for the
memory card); the port's own code has replaced that step by step
([roadmap](roadmap.md)).

## One source for the game

The game's code is Bellissima's C, used as a git submodule, not copied.
Bellissima keeps building the retail executables byte-identical; changes the
port needs that keep that true (types instead of raw offsets, no pointers
cast to `int`, names) are made there. Alphaville adds the platform under
that code, and its own versions of the functions and units it replaces,
which sit beside Bellissima's and not in it.

```
  game C (Bellissima: boot module, game program, movie player)
        │  calls Sony's SDK (libgpu, libgte, libspu, libcd, libetc, libapi)
        ▼
  PsyCross (submodule): the SDK reimplemented on SDL and OpenGL,
        │  with Psy-Q-compatible headers and a web build
        ▼
  Alphaville: what PsyCross does not cover, or what this game needs
   the platform (src/platform/):
    disc      → the player's disc image (.bin/.cue, .iso, .chd); files
                read at once
    input     → the keyboard and game controllers as the console's pad
    settings  → alphaville.cfg, changed during play by keys and a menu
                drawn over the picture (Dear ImGui)
    saves     → the memory card's files as files of the player's folder
   the game's (src/game/):
    replace   → the port's own versions of game functions and units
    programs  → the three programs linked as one, switched where the game
                called the BIOS
    memory    → the absolute addresses the game uses, mapped to host memory
    sound     → streamed music and the movies, read from the image
```

## The platform and the game

The port's own code is in two folders. `src/platform/` is what does not
depend on the game: `main.c` (the arguments, the log, PsyCross's window,
the order of the start), `disc.c` (the image, checked to be the game's
release), `input.c` (`controls.cfg`, the controller's record, the rumble),
`settings.c` (`alphaville.cfg` and changes during play), `overlay.cpp`
(the notes and the settings menu), `card.c` (the saves as files),
`prefs.c` (the player's folder), `log.c`, `trace.c` (the motion trace and
F9) and `bios.c` (the BIOS calls PsyCross cannot name). `src/game/` is
Ace Combat 2's: the replaced units, the memory map, the programs, the
clock, the wide view, the sound and the movies, and what it gives the
platform.

The rule: nothing in `src/platform/` includes a header of `src/game/` or
of Bellissima. The platform is compiled apart (the `alphaville_platform`
object library), with its own folder alone to include from, and the
`boundary` test (`tests/boundary.cmake`) names any include that crosses.
The game includes the platform's headers by their path
(`../platform/settings.h`).

The platform calls the game through `src/platform/game.h`, functions the
game defines (`src/game/game.c`): `alphaville_game_register` first of all,
then its options, its window, what it loads from the disc, its keys and
its run. Registering, the game gives the platform what is its own, and
the platform keeps the mechanism:

| The game registers | With | The platform keeps |
|---|---|---|
| the release it plays: title, region, volume, program | `alphaville_disc_expect` | finding, opening and checking the image; the messages |
| its settings' rows, in the menu's order (`src/game/config.c`) | `alphaville_settings_register` | reading, saving and changing them; its own rows `edges`, `dithering`, `sharpbilinear`, `resample` and `trace`, placed among the game's by `ALPHAVILLE_SETTING_PLATFORM` |
| its buttons, analog inputs, numbers, presets, the settings' keys and `controls.cfg`'s comments on them (`src/game/controls.c`) | `alphaville_input_register` | parsing and writing `controls.cfg`, `mode` and `rumble`, the record, the menu's button |
| the menu's kinds, and its groups of rows (the Extras, `src/game/extras_menu.cpp`) and an event hook | `alphaville_overlay_kinds`, `alphaville_overlay_group`, `alphaville_overlay_events` | the menu, the notes, the settings' keys |
| the [Cheats tab](cheats.md) and save editor (`src/game/cheats_menu.cpp`) | `alphaville_overlay_tab` | the tab bar |
| the motion trace's groups and lists by name | `alphaville_trace_names` | `trace=on`, F9, the file |
| a development build's scripted buttons and controller | `alphaville_input_scripted` | asking them at each read |

What stays the game's: the settings whose apply sets what the game's
replaced code reads (`vertices` and the other drawing settings,
`framerate`, `drawdistance`, `retarget`, `widescreen`, `hud`, `thinlines`, `model`,
`bilinear`, whose meshes are drawn only with `vertices=native`; `text`,
`pictures` and `movies`, which are for the game's pages and screens), the look,
the throttle and the target view, which the game's replaced code asks for
by name (`alphaville_input_axis`, `alphaville_input_held`,
`alphaville_input_number`), and the development build's options
(`src/game/develop.c`), which act on the game's code. Without a game's
registration the platform has its own settings, the menu's button and
its kinds in the table's order, so that its parts run alone (the unit
test).

## Open-source parts, and how they are used

| Part | What for | License |
|---|---|---|
| [PsyCross](https://github.com/OpenDriver2/PsyCross) | the SDK on SDL and OpenGL: graphics, geometry (with precision correction), sound (its SPU in software, on SDL's audio), the movie decoder, CD, pads | MIT |
| [SDL](https://libsdl.org/) | windows, input, audio and files on every platform (through PsyCross); on Android built from its source, the submodule `extern/SDL` at a release (2.32.10), Java activity included | zlib |
| [libchdr](https://github.com/rtissera/libchdr) | reading `.chd` disc images (through PsyCross); what it bundles: the LZMA SDK, miniz (which also inflates the PNG textures of the players' own models), zstd and dr_flac | BSD-3-Clause; public domain, MIT, BSD (of zstd's BSD or GPLv2), public domain or MIT-0 |
| [Dear ImGui](https://github.com/ocornut/imgui) | the port's overlay: the settings menu and the notes of settings changed by their keys ([settings during play](#settings-during-play)), on its SDL2 and OpenGL 3 backends (OpenGL ES 3 on Android and with `ALPHAVILLE_GLES`, OpenGL ES 2 on the web otherwise); a submodule at a release (1.93.1); its scalable font, ProggyForever; a list of kanji in its source, compiled in though unused | MIT; MIT; CC BY 4.0 |
| [cgltf](https://github.com/jkuhlmann/cgltf) | reading glTF 2.0, the players' own aircraft models ([models](models.md)); one header of its release 1.15, vendored unchanged in `extern/cgltf` with its licence; it bundles jsmn, a JSON parser | MIT; MIT |
| [Shinonome](http://openlab.ring.gr.jp/efont/shinonome/) (東雲フォント) | the Japanese releases' menu captions, for the console's Kanji ROM ([Every release in one binary](#every-release-in-one-binary)); its 16-dot font, 0.9.11, made into a C table by `tools/shinonome.py` | public domain |
| [Emscripten](https://emscripten.org/) | the web build | MIT / UIUC |

The submodule follows the `present` branch of a fork of PsyCross
([phoenix-nagase/PsyCross](https://github.com/phoenix-nagase/PsyCross)),
which carries what the port needs beyond upstream: the console's primitive
layout on any host, the screen kept as video memory, the SPU and the movie
decoder in software, the pads, timing and 64-bit fixes. Fixes that are not
specific to this game are offered upstream as pull requests (the first, its
portability fixes, is
[OpenDriver2/PsyCross#17](https://github.com/OpenDriver2/PsyCross/pull/17)).
Upstream's own changes are merged into `present` as they come, the fork's
kept where both did the same work: its sound stays on SDL's audio, not
OpenAL, and its screen in video memory (the merge's commit message lists
what was taken and what left out). Each new dependency's license is checked before it is added: Alphaville is
MIT-licensed, so its dependencies must be too, or under another permissive
license.

Static recompilers for PlayStation executables exist; Alphaville does not
need one, since the game is C. Their runtimes may still serve as references
for hardware details (the movie decoder, CD audio).

## Decisions

- **Draw the console's primitives, do not emulate the GPU's pixels:** the
  game builds polygons, sprites and lines in ordering tables; PsyCross draws
  them as triangles with VRAM as a texture. Resolution then costs nothing.
- **Precision:** the geometry coprocessor's results are integers, which is
  what makes polygons jitter at high resolution. The fork keeps where each
  projected vertex fell between pixels and draws polygons there
  ([Resolution](#resolution)). PsyCross's own way to it (PGXP, as in
  emulators) rides on its wider primitive tags, which the game cannot use
  ([Primitives](#primitives)), so it is off.
- **Memory:** the game reaches some memory by absolute address (the
  scratchpad, buffers below the programs, packs loaded at fixed places).
  The platform maps those addresses to host memory (`src/game/memory.c`).
  The game was written for 32-bit pointers; 64-bit hosts run it with the
  fixes in [64-bit hosts](#64-bit-hosts).
- **Programs:** the retail game loads its game program and movie player
  over each other from the disc. The port links all three into one
  executable and switches between them where the game called the BIOS.
- **Game data:** read from the player's disc image at run time; nothing
  from the game is in this repository, its builds or its CI.

## Hand-written assembly

Bellissima keeps some of the retail code as assembly, pulled in with
`INCLUDE_ASM`. The port builds none of it (`INCLUDE_ASM` is defined empty
for the game's units) and replaces each kind:

- **Program start** (`_start` in each program: the C runtime start, which
  clears the program's cleared data, sets the stack and calls `main`): the
  host's C runtime does this. Alphaville's `main` starts PsyCross and calls
  the boot module's `main`. `Exec`, where the retail game starts another
  program, returns to a loop in Alphaville's `main` (a `longjmp`, so the
  stack does not grow with each switch), which calls that program's `main`
  (`src/game/programs.c`; the EXEC record's entry point says which). It is
  to restore the program's initialised data and clear its cleared data
  too, as loading it from the disc did; until then a program started a
  second time finds its data as it left them. A mission does not need it:
  the game program runs its missions, debriefings and menus without
  leaving, and starts another program only for a movie (the intro again
  when the title has been left alone, the endings), which then starts the
  game program anew.
- **BIOS calls** (the stubs that jump into the BIOS's A0, B0 and C0 tables,
  in `save_card.c` and the programs' `libapi.c`): C functions. PsyCross has
  most of them; a few are stubs that do nothing yet. Those whose names the
  host has (`open`, `read`, `write`, `close`; Windows' `EnterCriticalSection`
  and `ExitCriticalSection`) and the card's other file calls are in
  `src/platform/bios.c`; `src/platform/bios.h`, included in the game's units, renames the
  calls to them. The memory card's calls fail there: the game's card code
  that made them is replaced ([Saves](#saves)).
- **The SDK's own code** (Bellissima's `lib*.c` units: libgpu, libgte, libcd,
  libspu, libetc, libapi and the C library's printf): not built; PsyCross
  is the SDK, and the host's C library has printf.
- **Link tricks** (`commons.c`): its definitions only place the commons
  where the retail linker did. The port keeps the definitions and drops the
  placement (the section and alignment attributes, defined away in
  `src/game/prelude.h`). A name for part of another object (an offset into
  it, or a second name the assembler gave it) is C in Bellissima: a member,
  the object and an offset, or `PART_NAME`, which is a pointer into the
  object for a host (Bellissima's `docs/port.md`). The port needs nothing of
  its own for them.

## The console's numbers

The game's decisions are made on whole numbers, many of them from libgte's
math: the sines the rotations are built from, the arctangents of the
bearings, the square roots of the distances. PsyCross is the SDK, and where
its math is not the console's to the unit the actors steer elsewhere: with
its own sine table and arctangent, mission 10's formation climbed past the
ceiling where the console's levels off. So PsyCross's libgte
(`src/psx/LIBGTE.C`) is the console's:

- its tables are the ones the game links (Bellissima's `src/dat00/libgpu.c`):
  `rsin_tbl` for `rsin` and `rcos`, `rcossin_tbl` (Sony's, whose cosines
  are not `rsin`'s) for the `RotMatrix` family, `ratan_tbl`, `sqrt_tbl`
  and `inv_sqrt_tbl` (the `gte-tables` test holds them to it);
- `catan` is Sony's twelve CORDIC steps, not `ratan2`'s table (they are a
  unit or two apart on most tangents; `catan(0)` is 1);
- `RotMatrix` builds the matrix product for product as the library does,
  each one shifted on its own; the `VectorNormal` family is the GTE's, by
  `inv_sqrt_tbl` on whole numbers, not a square root in floating point;
- the GTE's leading-zero count counts a negative number's leading ones.

Sums that pass 2^31 wrap there, as the console's do, rather than leaving
it to the compiler. The `unit` test checks these against the console's
values, and the `console-N` tests every actor, step by step, against a
trace of the console's own game an emulator recorded with the same
controller ([releases](release.md#the-consoles-game-a-trace-and-a-movie)).

### Memory the game reads before writing

The game reads a few things before it has written them: a target record's
heading difference and its bearing to the target in the step an actor
first takes a target, words of an actor slot's record its reset leaves
alone. On the console that is whatever the memory held before, in a
flight started from the menus words of the menus' last drawing, which no
two ways through the menus need share. The port starts from memory set to
zero, on every platform, so it reads 0 there: the same game everywhere,
if not the console's leftovers. In mission 10, after the menus, the close
enemy's target record held 0xE6000000 on the console: for the few steps
until the game writes the difference, the enemy speeds up there where the
port's slows down. To compare with the console, a trace of the console's
game carries the words it started with and the port sets them
([releases](release.md#the-consoles-game-a-trace-and-a-movie)); then all
of the 30 missions with a flight fly as the console's do, actor for
actor, for the minute and a half traced, with the console's heap
([below](#the-heap-at-the-consoles-sizes)).

## The same numbers on every platform

The game's own arithmetic is on whole numbers, which every platform does
alike: 32 bits that wrap as the console's (`-fwrapv`), `char` signed, `u_long`
32 bits. The port's own code keeps finer state in doubles (the player's
turns with steps shorter than the game's, `src/game/turn.c`, which reach
the game's whole angles; the camera's and the HUD's places between steps),
and a double can come out a unit in the last place apart on two platforms,
which can round an angle unit the other way. So:

- a multiply and an add are each rounded, never fused into one
  (`-ffp-contract=off`: GCC and clang fuse them on ARM64, which x86-64
  cannot; MSVC fuses nothing unasked);
- the 32-bit Linux build does its doubles in SSE2's registers, not the
  x87's 80 bits (`-msse2 -mfpmath=sse`);
- sine, cosine, arctangent and power are the port's own
  (`src/game/fmath.c`), made of IEEE 754's basic operations and the square
  root, which every platform rounds alike, not each C library's.

The `unit` test holds their bits to the same values on every platform it
runs on.

Its locals are the same: a few the game reads before setting, and some
functions that end without their result, where the console reads what a
register or a stack slot held from earlier code. A host compiler's value
there is undefined and differs from platform to platform. So Bellissima
gives each a value for a host, empty in the console's build: `UNSET_INIT`
on the local, `FELL_OFF` at the function's end, `RETURN_UNSET` for a bare
`return`. The value is the console's where its code fixes one and a caller
reads it (`vec_len_near_unit`'s 0x3FE8, from a branch's delay slot), else
0. `tools/game_warnings.py` finds them with clang's warnings and CI allows
none ([Testing](testing.md)).

## Compiling the game

`cmake/Game.cmake` compiles the C of the three programs for each of the six
releases ([Every release in one binary](#every-release-in-one-binary)):
the boot program (Bellissima's `src/*.c`), the game program (`src/dat00/`)
and the movie player (`src/dat01/`), without the SDK's units (`lib*.c`). `src/game/prelude.h` is forced into each unit before its first
line. It includes PsyCross's SDK headers and marks Bellissima's
`include/psyq/` ones as included (but its `libapi.h`, whose prototypes the
game's own headers agree with), and gives the forms of Bellissima's
`docs/port.md` the port's meaning: `SCRATCHPAD` and `FIXED_RAM` reach
memory `src/game/memory.c` allocates; a fixed address the port has not
mapped is a compile error naming it. The compiler is told to read the C as
the console's compiler did where a host's would differ: commons merged
(`-fcommon`), `char` signed, signed arithmetic wrapping, no type-based
aliasing, and `inline` as GNU C89's (an external definition too).

What the game reads from the disc at build time in Bellissima, the boot
program's two title images (`assets/boot_image0.inc`, `boot_image1.inc`),
is empty here (`src/game/assets/`): the port reads them from the player's
disc when it starts ([The disc](#the-disc)).

Every host compiles and links the whole game, 64-bit ones included
([64-bit hosts](#64-bit-hosts)).

## Three programs, one executable

The retail programs were linked apart, so some names are defined in more
than one: each program links its own copy of the CD loader, the CD queue and
the memory card code, and each has a `main`. In one executable each needs a
name of its own, by a means that works the same with MSVC, GCC, Clang and
Emscripten, so not the linker's (symbol prefixes with `objcopy`, aliases,
weak symbols).

The build writes a header for each program of each release,
`game_renames.h`, of `#define name release_program__name` lines
(`usa_boot__main`, `eur_dat00__cdq_state`), which the prelude includes
last, so every unit of the program renames the same names, in definitions
and uses alike, and the SDK's headers before it are untouched. The names
are every function and object in the symbol files of any release and
program (Bellissima's `config/*/symbol_addrs*.txt`), and the functions the
port's replacements and development code define, less those the SDK
(PsyCross's headers) or the host's C library has. Data only the C defines
is not renamed: tentative definitions of it merge as commons, which is how
the releases share the port's large buffers
([below](#every-release-in-one-binary)).

No name is at the same address in two programs' symbol files, so none of
them is shared. The programs share memory by address instead: the game's
state at 0x80010000 and the file table at 0x80016800, through `FIXED_RAM`,
which maps both into the port's memory once for all three. The game
program and the movie player also read the file table's first word by the
name `D_80016800`; `src/game/memory.c` defines that name as the file table
itself, so it is one object with what `FIXED_RAM` reaches.

`src/game/programs.c` runs the programs' `main` functions of the release
the disc is, by their entry points (`_start` in the symbol files), which is
what the EXEC record the game passes to `Exec` gives.

## Every release in one binary

One build plays all six releases: USA (`REGION_USA`), Europe, France and
Germany (`REGION_EUR`, `REGION_FRA`, `REGION_GER`, the PAL ones) and Japan
(`REGION_JPN`, `REGION_JPN1` for Rev 1). The disc chooses
([The disc](#the-disc)); there is no setting.

Why one binary: a player has one program to get and to start whatever
disc they own, the packages and the tests stay one of each, and the port's
code, which is the same for every release, is compiled once. Bellissima
builds each release from the same C with its region's macros; the port
compiles that C once for each release and program (`cmake/Game.cmake`,
`game_<release>_<program>` object libraries), and links them all.

- **Names apart.** Each build's renames (above) carry its release, so
  `usa_dat00__flt_frame` and `eur_dat00__flt_frame` are two functions. The
  port's own code is compiled once, and reaches the game through
  `alphaville_release` (`src/game/release.h`): for each release its boot
  file, volume date, rate, entry points, title images' addresses, and a
  table of each program's functions and objects the port calls
  (`src/game/release_part.c`, compiled in each build, so that the renames
  pick that build's). `cmake/Game.cmake` writes the table of releases,
  `game_releases.c`, from Bellissima's `config/<release>/region.mk` and
  symbol files.
- **Builds shared.** The movie player's C is the same in Europe, France and
  Germany, and in USA and Japan's two (no region macro decides anything in
  it but PAL's rates), so it is compiled twice, not six times: `eur_dat01`
  serves the three PAL releases, `usa_dat01` the other three. The boot and
  game programs differ in every release, and are compiled for each.
- **Memory shared.** Each build has its own copy of the game's data, a
  few hundred KB, and the port's buffers in replaced units would be six
  times as large: the game's heap (`sys_heap`, 6.4 MB) and the title
  images' buffer by `SHARES(name)` (the definition in Bellissima's unit
  made a common, `ALPHAVILLE_SHARED_CLEARED`, so all six merge into one),
  and the replacements' large buffers as `alphaville_*` globals, which
  are not renamed and so are one object (`ALPHAVILLE_SHARED` for those
  with an initial value). Only one release runs in a process, so none of
  them is used by two. PsyCross's vertex buffer is allocated, not static.
  The executable's data stays under the 16 MB the primitives' tags reach
  ([64-bit hosts](#64-bit-hosts)).
- **The release's rate.** The PAL releases run at 50 Hz, the game's step
  every other blank as in the others, so 25 steps a second; every per-step
  amount the region macros do not change runs at five sixths of the
  speed, as on the console. The port's clock, its frames between, the
  menus' rate, the movies' pace and the development options' times take
  the release's (`alphaville_release_vblanks`, `alphaville_release_steps`,
  `alphaville_clock_set_steps`); the picture still fills the window (the
  PAL screen's offset is the console's TV's, not the port's).
- **Japan's text.** The Japanese releases draw their menu captions from
  the console's BIOS Kanji ROM (`Krom2RawAdd`, by Shift JIS code), which is
  no part of the disc. The port gives them the Shinonome 16-dot font's
  glyphs (東雲フォント, public domain, from the efont project), in the
  ROM's form, 16 dots by 15, two bytes a row, for all of JIS X 0208; a code
  it has no glyph for is blank. `tools/shinonome.py` writes the table,
  `src/game/kanji_shinonome.c` (217 KB in the executable), from the font's
  `shnmk16.bdf`: Shinonome's glyphs use all 16 rows, so the two
  neighbouring rows most alike become one (the same row twice in two
  glyphs of three). `src/game/kanji.c` finds a code's glyph, and
  `src/game/replace/dat00/font_kanji.c` is Bellissima's two readers on
  it: the game's int cannot hold a host's pointer, which is why the ROM's
  call is not answered as such. The 12-dot captions are the game's own
  shading of the 16-dot glyph, as on the console. The rest of their text,
  from the disc's 2D, is the game's.
- **Saves.** Each release's card file is its own name, as on the console
  (`BASLUS-00404ACECMBT2`, `BESCES-00699ACECMBT2`, `BESCES-00901...`,
  `BESCES-00902...`, `BISLPS-00830ACECMBT2`), so each reads only its own;
  Japan's two pressings share theirs, as they did on a card. Settings and
  controls are the same for all.

What it costs, on one Mac with 8 jobs and no compiler cache: the game's
objects build in 12 s (75 s of CPU), against 3 s (10 s) for the USA
release alone; the executable is 7.7 MB against 2.8 MB, its code 6.1 MB
against 2.2 MB, its data 12.4 MB against 14.2 MB (the shared buffers
above). A build for fewer releases: `-DALPHAVILLE_RELEASES=usa;eur`.

## Replacing game code

The port can supply its own version of a function of the game, or of a
whole unit, while the rest still comes from Bellissima and follows its
renames and types. The replacements are in `src/game/replace/`, one file
for each unit of Bellissima's that has any, under the program's name and
the unit's (`src/game/replace/dat00/cd_queue.c` for the game program's
`src/dat00/cd_queue.c`). Each starts with a note on why, and says what it
replaces in lines `cmake/Game.cmake` reads:

- `REPLACES(name)`: the function `name`. The build writes a copy of
  Bellissima's unit with that function's definition renamed (to
  `BELLISSIMA(name)`, `bellissima__name` after the program's renames) and
  declared under its own name, the replacement after it, and compiles
  that in place of Bellissima's. So the replacement is in the same unit:
  it uses the unit's types and statics, defines `name` for every caller,
  those in the unit included, and may call the original as
  `BELLISSIMA(name)`. A definition is found as a line that starts with
  the function's type, then its name, its parameters and the brace that
  opens its body (Bellissima's style); the copy says, by `#line`, that it
  is Bellissima's file, so errors and debuggers point there.
- `REPLACES_UNIT`: the whole unit. The file is compiled in its place, with
  the prelude and the program's renames like any unit of the game.

A replacement must not outlive what it replaces. When Bellissima renames
or removes the unit, or the unit no longer defines the function, CMake
stops with the replacement's name and what is missing. The `REPLACES`
line itself refers to the original (`src/game/replace/replace.h`), so a
function that is still mentioned but no longer defined there fails to
compile or to link. A file with no `REPLACES` line is an error as well.

Replaced now:

| What | Why |
|---|---|
| `cdq_update` in each program's `cd_queue.c` | files are read from the image at once, not through the drive ([The disc](#the-disc)) |
| `pad_decode_all` in the game program's `pad_init.c` and the movie player's `pad.c` | the keyboard and game controllers, not the pad driver's buffers ([Input](#input)) |
| `pad_set_act` in the game program's `pad_init.c` | the vibration rumbles the game controller ([Input](#input)) |
| `pad_read` in the game program's `pad_read.c` | an analog throttle and rudder from any game controller, and △ held for the target view ([Input](#input)); the reads between two game steps ([The player on the clock](#the-player-on-the-clock)) |
| `cam_follow` in the game program's `fx_spawn.c` | the look and the target view turn the flight's camera ([Input](#input)); the camera placed for each frame from the player's aircraft on the clock |
| `plr_throttle` in the game program's `plr_flight.c` | the analog throttle's rate follows the pull ([Input](#input)) |
| `plr_update_attitude`, `plr_update_matrices` and `plr_update_ground` in the game program's `plr_flight.c` | the player's step shared among the logic steps of a game step, each with the controls read then ([The player on the clock](#the-player-on-the-clock)) |
| `tgt_frame` in the game program's `ai_script.c`, `hud_phase_events` in its `hud_msg.c` and `snd_play` in its `font_print.c` | what the logic's clock runs, and the HUD's times and tones in the frames between ([What the clock runs](#what-the-clock-runs)) |
| `flt_update` in the game program's `plr_flight.c`, and `demo_replay_load_frame` in its `demo_replay.c` | the gun's rounds, the missiles, the debris, the smoke and the explosions move by the logic step's share of their amounts, around the game's step ([Amounts per step](#amounts-per-step)) |
| `hud_msg_draw_box`, `hud_banner_draw` in the game program's `hud_msg.c` | the radio's messages and the banners stay on the screen while the view is turned ([Input](#input)) |
| `hud_draw_gauges` in the game program's `flt_init.c` | behind the aircraft, the speed and the altitude stay on the screen while the view is turned ([Input](#input)) |
| `hud_frame` in `hud_init.c`, `hud_draw_markers` in `hud_targets.c`, and `obj_draw_all`, `mdl_draw_lit`, `mdl_draw_gt` and `obj_draw_exhaust` in `flt_main.c` of the game program | the HUD and the player's aircraft drawn for the turned view ([Input](#input)); with `model=replay`, the aircraft behind it from its whole model |
| `map_draw`, `map_draw_rows`, `map_draw_rows_high` and `map_draw_objs` in the game program's `flt_main.c` | the ground and the map's objects placed without the game's rounding of the camera's place, and given to the GPU as meshes, uncut ([Resolution](#resolution)) |
| `mdl_draw_ft`, `mdl_draw_gt`, `mdl_draw_lit` and `obj_set_part_trans` in the game program's `flt_main.c` | the missiles, the actors and the player's aircraft seen from behind given to the GPU as meshes, placed without the game's roundings ([Resolution](#resolution)) |
| `obj_draw_lines`, `obj_draw_sprites`, `obj_draw_exhaust` and `obj_draw_all` in the game program's `flt_main.c` | the gun's rounds, the smoke, the explosions, the shadow, the exhausts, the rain, the stars and the debris given to the GPU as meshes, placed without the game's roundings ([Resolution](#resolution)) |
| `hud_draw_markers` in the game program's `hud_targets.c` | the target boxes drawn where their targets fall between the console's pixels ([Resolution](#resolution)) |
| the card's calls (`card_init`, `card_stop`, `card_check`, `card_load_dir`, `card_dir_count`, `card_read_file`, `card_write_file`, `card_format`) in the boot program's `save_card.c` and the game program's `card_event.c` and `save_card.c` | saves are files, not a card driver's BIOS calls and events ([Saves](#saves)) |
| `cdld_init`, `cdld_vsync`, `cdld_start`, `cdld_stop` and `cdld_set_channel` in the game program's `cd_loader.c` | streamed music and speech are read from the image and decoded by the port, with no drive commands ([Sound](#sound)) |
| `mov_play` and `main` in the movie player's `movie.c` | a movie's sectors are read from the image, its sound queued and its frames decoded and drawn by the port ([Movies](#movies)) |
| `filetab_read`, `filetab_entry`, `sys_init_files`, `boot_load_step` and `sys_load_tim_pack` in the boot program, `filetab_entry` and `sys_init_files` in the other two, `cdq_load_list` in each `cd_queue.c`, `menu_link_parts` (`menu_init.c`), `flt_link_mission` (`flt_init.c`) and `demo_link_data` in the game program | addresses the game keeps in 32-bit words, and a table it reads at address 0 ([64-bit hosts](#64-bit-hosts)) |
| `flt_frame`, `flt_draw`, `sky_draw`, `map_draw`, `map_draw_rows`, `map_draw_objs`, `mdl_draw_gt` and `mdl_draw_ft` in the game program's `flt_main.c`, `demo_frame` and `demo_draw` in its `demo_main.c`, and `demo_replay_load_frame` in its `demo_replay.c` | the flight, its replay and the title's demo drawn between the game's frames, and what they place between the console's pixels ([The frame](#the-frame)) |
| `menu_print_typed` in the game program's `menu_widgets.c` | it writes into the game's string constants, which a native host keeps read-only ([64-bit hosts](#64-bit-hosts)) |

A development build (`-DALPHAVILLE_DEVELOPMENT=ON`) also takes the files of
`src/game/develop/`, written the same way, for what only those who test the
port use: `title_screen_update` in the game program's `title_screens.c`
starts the mission `--mission N` names ([Releases and development
builds](release.md#development-builds)). A unit may be replaced in both:
the development file's functions are then replaced as well, its file
after the other in the unit's copy (`flt_main.c` of the game program);
one function replaced in both, or a whole unit with a file in the other,
stops the build.

Bellissima fixes in its own C what a host runs differently from the
console when the fix keeps the console's bytes (its docs/port.md): two
workarounds the port carried, for the debrief's menu entries and the title's
load screen, went once it did.

## Primitives

On the console a primitive starts with one word, its tag: the address of
the next primitive in 24 bits and its own length in 8. PsyCross by default
widens the tag (`USE_EXTENDED_PRIM_POINTERS`: a host pointer, a length and
an index for its precision correction), so that a game recompiled against
its headers gets larger primitives and ordering table entries.

This game cannot take the wider tag. Its packets sit inside structures of
fixed size, it steps through packet buffers and ordering tables by the
console's sizes (four bytes an entry, 20 a sprite), reads and writes tags
as words, and keeps drawing environments inside its own records. With the
wider tag an ordering table it cleared ran over what followed it.

So the port builds PsyCross with `USE_EXTENDED_PRIM_POINTERS=0`
(`cmake/PsyCross.cmake`), for the game and for PsyCross alike: tags,
primitives and environments have the console's layout, and nothing in
Bellissima changes. On the fork that layout works on any
host:

- a tag holds the low 24 bits of the next primitive's address, and the
  next primitive is the address with those bits in the 16 MB from a base
  the port gives PsyCross (`PsyX_SetPrimBase`, from
  `alphaville_memory_init` in `src/game/memory.c`). The game's primitives
  and ordering tables are all in the executable's own data, the game's
  and the port's copy of the console's memory, about 12 MB with
  PsyCross's and every release's: the base is 0 on the web, where that
  data is at the bottom of memory, the start of the executable's writable
  sections on Windows, of its data on Linux, and of its `__DATA` segment on macOS; `alphaville_memory_init`
  stops with a message if that data outgrows 16 MB. A packet outside
  those 16 MB is lost: one before the base is taken for the one 16 MB
  on, past the program's end (a test's own packets are therefore in one
  block whose start is the base, `tests/mesh.c`). The game's own copies of tags
  (`setaddr(p, getaddr(ot))`, a tag masked with `0xFFFFFF`) stay right,
  and nothing depends on the size of a pointer;
- a packet is read as the console's GPU reads it, a run of commands after
  the tag;
- `DRAWENV` is the SDK's 92 bytes.

`src/game/frame.c` checks the sizes at compile time. What is given up is
PsyCross's precision correction, which finds a vertex's precise copy by the
index in the wider tag; the fork's sub-pixel vertices take its place
([Resolution](#resolution)).

## 64-bit hosts

The game's C was written for the console's 32-bit pointers. A 64-bit host
(macOS on arm64, Linux and Windows x64) builds and links all of it; what
differs is handled where it lives:

- **Primitive links** stay the console's 24 bits, resolved within a 16 MB
  arena that holds the executable's data, the game's primitives and the
  port's copy of the console's memory alike ([Primitives](#primitives)).
  Native links were the other way; they would change the size of every
  packet the game lays out by the console's sizes, while the arena changes
  nothing in the game.
- **Addresses in 32-bit words.** The game keeps some addresses in `int`
  fields: the file table's entries, the load list `cdq_load_list` fills,
  the boot program's file offsets, the mission block's sections, which it
  relocates in place, the menus' two entries after a flight. All of them point into the arena or the console's
  memory, so `alphaville_ptr32` (`src/game/memory.c`) gets the address
  back from its low 32 bits; the replacements in
  [Replacing game code](#replacing-game-code) use it. On a 32-bit host it
  returns the address itself.
- **Where the executable is loaded.** Those low 32 bits are only
  unambiguous while the arena's do not fall among the console's main
  memory's (0x80000000 to 0x80200000). Linux's position-independent
  executables and Windows' address space randomization load the executable
  at a random address, above 4 GB on a 64-bit host, whose low 32 bits can
  be anything: a game that fails at random. So the port links it at a fixed
  address there (`-no-pie`, `/DYNAMICBASE:NO`; `alphaville_fixed_address`
  in `CMakeLists.txt`), for its unit tests too. macOS moves its executables
  by less than 4 GB from 0x100000000 (measured under 80 MB) and the web's
  memory starts at 0, so they need nothing. Android loads the game as a
  library where the system chooses, so a small loader (`libmain.so`,
  `src/platform/android_loader.c`) reserves room whose low 32 bits are
  clear and loads it there ([Android](android.md#the-project)). Wherever it is, the game checks
  at start (`alphaville_memory_clashes`, `src/game/memory.c`) and stops with
  a message rather than run with ambiguous addresses.
- **`u_long`** is 32 bits for the game (`src/game/prelude.h`), as the
  console's: the game stores packet words through it and lays out
  ordering tables with it, and an LP64 host's `unsigned long` is 64 bits.
  PsyCross takes it only as a pointer to words it reads as 32-bit.
- **The scratchpad** is 2 KB on a 64-bit host (`memory.h`): the game's
  types laid over it have pointer members and are larger there.
- **Memory the console lets the game read or write** and a native host
  does not: the table the demo reads at address 0 (`demo_link_data`), the
  string constants `menu_print_typed` cuts short.
- **Bellissima's records with pointer members** (display slots, fonts,
  windows, the player's record, the effect sprites, the missiles) are
  larger on a 64-bit host, and some of the game's stack buffers are
  smaller than what a callee reads or writes, which the console's frame
  layout hid. Bellissima's C steps through those records and allocates
  them by their C size, reads pointer tables as pointers, sizes the
  buffers to what is used, and keeps the HUD block's offsets as offsets
  (`HUD_SECTION`): forms that keep the console's bytes, so they live there
  ([its docs/port.md](https://github.com/phoenix-nagase/bellissima/blob/main/docs/port.md)),
  not in the port.
  `col_find_obj`, which finds what a missile hits, read the missile's side
  from the word at the console's offset, where a 64-bit host has half of
  the owner's pointer: a missile hit its own side or flew through an
  enemy's by chance, differently from run to run (one flight of mission 25
  in ten or so). The `logic` tests ([testing](testing.md)), which play
  each mission twice and compare the states, found it; Bellissima now
  reads the missile by its fields (bellissima#85).
- **The heap** counts those records at their console sizes as well
  ([below](#the-heap-at-the-consoles-sizes)).

### The heap at the console's sizes

The game takes its records and a mission's files from its heap, 0x138800
bytes (`sys_heap_alloc`), and reads how much is left once: the replay
after a flight records as many steps as the rest of the heap holds, 210
at most (`flt_init`). The records the game allocates by their C size
take more of it on a host, some 3 KB in a flight (the display slots, the
pointer tables, the player's record, the effect sprites, the missiles,
the HUD's block, the fonts), and the port draws the sky's band with twice
the console's primitives. In mission 33, whose heap is the fullest, the
replay then held 206 steps where the console's holds 209, and started
three steps later.

So the port counts every block at its console size beside its own. The
build writes each of the game's `sys_heap_alloc(SIZE);` calls whose SIZE
has a `sizeof`, or a macro the port changes (`SKY_BAND_PRIMS`), as
`ALPHAVILLE_HEAP_COUNTED(SIZE, CONSOLE)`, CONSOLE the same expression
with the console's numbers (`cmake/Game.cmake`). Those numbers are in
`src/game/console_sizes.txt`, which `tools/console_sizes.py` writes: it
finds every such allocation in Bellissima's units and measures each
`sizeof` and macro with clang for the console's processor, as
Bellissima's own syntax check compiles them, in every release (the
`console-sizes` test checks the table is current). A `sizeof` the table
lacks stops the build. The port's `sys_heap_alloc` (the game program's
`font_kanji.c` replacement) keeps, for each block whose sizes differ,
where it is and the bytes beyond the console's, forgetting the blocks the
game takes the heap back below (`src/game/memory.c`). The game's limit,
0x138800, applies to the console's count; the heap is 16 KB larger, for
the host's bytes beyond it. `flt_init`'s replacement sizes the replay's
buffer by the console's count. A trace of the console's game says the
heap the flight took and the replay's length (`heap used= replay=`), and
the `console-N` tests hold the port's count to it, byte for byte, in
every mission.

## The frame

`src/game/frame.c` does, where the game ends a frame, what the console did
by itself (`frame.h`, included through the prelude, renames the calls):

- `VSync`, when it waits: PsyCross takes the window's events, which
  includes the keys and game controllers the game then reads
  ([Input](#input)), as the BIOS read the pads at each vertical blank;
- `PutDispEnv`: PsyCross's scene ends, which shows what was drawn in the
  window. A game written for PsyCross calls `PsyX_EndScene` itself.

The game paces itself with `VSync`: the menus wait for the next vertical
blank, the flight and the demo for two since the last wait (30 frames a
second). PsyCross counts the blanks from the host's clock, so the game
keeps its rate whatever the window's.

**The flight at the display's rate** (`framerate=interpolation`,
[settings](settings.md), [plan](refresh-rate.md)). The port's `flt_frame`
(`src/game/replace/dat00/flt_main.c`) runs the game's frame, then draws
more frames before the next update. Those frames are the game's frame with
its update left out, as when paused, without the pause's menu, the camera
where the update left it and the BIOS's random numbers put back. Each
frame is drawn with the camera and the player placed between their last
two poses, by the time since the update (positions in a straight line,
angles the short way, matrices by their quaternions), and so are the other
aircraft, the player's shadow and the map's scroll; the missiles, the gun's rounds, the debris,
the smoke and the explosions are drawn where their own finer state was at
the frame's time ([Amounts per step](#amounts-per-step)), in the replays
the last three of them; the newest are put back after it. The replay after a mission (the flight's phase
`0x40`) and the title's demo play a recording back, a frame of it each
update; the demo has a frame of its own (`demo_frame`, `demo_draw`), which
the port replaces the same way (`src/game/replace/dat00/demo_main.c`), and
between two frames of a recording each thing is placed between its place
in the frame before, found by where it was (the recording packs the
things into the slots in its order), and the newest; the recording's
start, its loop and a change of the replay's view are cuts
([plan](refresh-rate.md)). The update's own frame shows the pose before, so
the picture is one update behind the game; its HUD, which works out some
of the game's targeting as it draws, runs with the newest, and puts the
frame's poses back for what it draws from them (the target boxes, the
ladder's angles, the radar and the map). The ladder's, the tapes' and the
radar's angles are the aircraft's on the clock to the nearest unit in
every frame (`alphaville_player_hud_angles`, `hud_msg.c`): at a whole time
the frame draws the player's record itself, whose angles the game reads
from its matrix cut toward zero, a unit off the frames between's. While the
flight runs so, the game's `VSync` does not wait; the window's swap waits
for the display (its vertical sync), and `frame.c` keeps the clock: an
update is due each 30th of a second, and a frame is drawn between while
one is not. A swap's wait close to the display's period counts as exactly
one, so that the count of frames for each update holds steady (four at 120
Hz) rather than drifting by a frame now and then.

The menus (the title's and the briefings' screens, `sys_mode` 2 and 3)
update 60 times a second. With `framerate=interpolation` the port has PsyCross
keep each of their scenes and draw it again between the last two
(`PsyX_Between_*`, [refresh rate](refresh-rate.md)): the update's frame at
the scene before's places when it is shown, and the frames between in the
game's wait for the next update (`VSync`), which then does not wait, the
window's swap waiting for the display, an update due each 60th of a second
by the same clock. The title and the menus show their frames at
`ResetGraph(1)`, which they call before `PutDispEnv` and which ends
PsyCross's scene, so `frame.c` takes that call as a frame's end too. Under
`--fast` the frames are those of a display of 120 a second, or
`--menus-rate`'s. A scene that cannot be drawn again (the first, a mesh's)
is shown as drawn, and its wait is the console's. At a change of screen
(of the program, or of the game's `sys_mode`) `frame.c` asks PsyCross for a
cut (`PsyX_Between_Cut`): the new screen's first scene is drawn as it is,
with nothing between it and the last one of the screen before. With
`framerate=console` the menus' scenes are not kept: one frame is shown for
each update, and the game's `VSync` waits as the console's. A change of
`framerate` waits for a step of the flight's
(`alphaville_settings_step`); in the menus `PutDispEnv` puts it in effect
at once.

A development build's `--fast` ([testing](testing.md)) turns on the fork's
virtual time instead: no blank follows the clock, and a wait makes the
blanks it waits for at once, with what each does on the console (the
drive's interrupts, the game's vertical-blank callback, the sound's share
of samples, mixed and dropped). The game then runs as fast as the host
draws it, on its own time. A loop that reads the counter or the drive
without waiting gets a blank every 64 reads.

**The screen keeps its frames**, as the console's frame buffer does: on
the fork, PsyCross draws what is on screen to a render target for each
display area the game shows, the window's size, with room at its sides
(or above and below) for the wide view, and the scene's end shows the
display's area in the window, at its shape ([Widescreen](#widescreen)). A frame
that draws over part of the last one, or draws nothing, shows the rest as
it was, and each buffer of a double-buffered display keeps its own: the
game's two buffers are two display areas, each with its target. A new
target starts with what video memory holds at its area (what the game
cleared or loaded there, or its frames as they were stored), and one
no display has used for 300 frames is let go. A frame shown is stored at
its display area in video memory on the GPU, scaled to the console's
pixels; PsyCross's copy of video memory, which the game's images are
written to and read from, has it only when the game reads there (`StoreImage`,
`MoveImage`), writes there in part, or draws a texture or a palette from
there: the flight does none of these. Its texture of video memory is
updated a rectangle at a time, as the game writes them (a palette a game
step in the flight). (Each frame used to be read back from the GPU, twice,
and the whole of video memory uploaded again for each write, the CPU
waiting for the GPU at each: [what a frame costs](draw-distance.md#what-it-draws-and-costs).) The
boot program counts on it: its second screen is drawn piece by piece and
then held for as long as the loading takes, and its fades lay a
subtracting tile over the held picture each frame. (PsyCross drew straight
to the window before, which keeps nothing between frames, and the port
left empty frames undrawn to hold the last.)

**Fades.** The game fades in three ways, all the console's drawing:
the boot program subtracts a dark tile from its held screen each frame,
or draws its sprites darker; the title and menus draw their pictures with
a lower brightness (the polygons' colour); the flight and the demo lay a
semi-transparent quad over the whole frame, subtracting (to black at a
mission's end) or adding (haze). Those quads, and labels such as the
demo's, come after a texture-page packet with "draw on the display" off,
which only matters on the field shown of an interlaced display; PsyCross
took any drawing without it for off-screen drawing, and they never
reached the screen. The fork draws on screen whatever lies in the
display area (the title screen and the menus, 320x480 and interlaced,
where the SDK leaves it off, were the first case of it).

**Sprites and drawing areas, as the console draws them.** A sprite whose
texture runs past its texture page's edge (u + width past 256) wraps to the
page's other side on the console, its texture coordinates being bytes;
PsyCross clamped it, stretching the edge's last texels across the rest (the
flight's damage display, whose aircraft starts 8 texels from the edge, was
a block of colour). The fork draws such a sprite in pieces, one for each
part of the page it reads. A drawing area's second corner (the `E4`
command) is its last column and row, inside the area; PsyCross left them
out, so every area, the screen's too, lost a column and a row (the radar's
contents stopped a pixel short of its frame). The area's scissor in the
render target is computed in floats, and its edges are now rounded: a
truncated x.999 lost the area's last pixel at every window size. These were
found with GPU dumps (`--gpudump`, [releases](release.md)), which record
what the game sends the GPU as the console's libgpu would, and the
`radar-WxH` tests ([testing](testing.md)) check the radar at six window
sizes.

## The clock

The game's logic has no time in it: the flight runs a step, draws it and
waits a 30th of a second, and everything it moves is an amount per step
(Bellissima's [notes on porting](https://github.com/phoenix-nagase/bellissima/blob/main/docs/port.md),
"What a step is", and its `PERFRAME` tags, which mark each such place and
say what it becomes with a step of another length). Its times are counts
of steps: `sys_frame_count` for the flight, `flt_phase_time` for the
flight's phase, `plr_stage_time` for the player's stage of it. To run the
logic at the display's rate ([roadmap](roadmap.md), 0.6) each of those
places is to become a function of the step's length, `dt`, in game steps
(30ths of a second): a half at 60 a second, 5/24 at 144. This is what they
are converted on.

**The logic's clock** (`src/game/clock.c`) keeps what the counts cannot:
the fraction of a game step. A logic step covers the times from `t` up to
`t + dt`, and a count's time is the count plus the clock's fraction. The
step's length is a fraction of whole numbers (`alphaville_clock_begin(num,
den)`), so that a rate's steps add up to game steps exactly: 24 steps of
5/24 are five game steps, with no drift. For a count as the game reads it
in a step, the clock answers the two questions the game asks of its
counts:

- `alphaville_clock_crossed(count, n)`: whether the count's time is at `n`
  in this step, the game's `count == n` (`PERFRAME(timer)`): true in one
  step, whatever the steps' length;
- `alphaville_clock_every(count, period, offset)`: how many of the times
  with `(count + offset) % period == 0` lie in this step, the game's test
  for what it does on the steps a count picks, each actor often on its own
  by its number (`PERFRAME(every)`).

With steps of 1 the fraction stays 0, and both are the game's own tests.

**The game's own step runs when the clock completes a game step.** The
port's `flt_frame` (`src/game/replace/dat00/flt_main.c`, `logic_run`) runs
one logic step for each frame it draws. What is not converted yet, which
for now is all of the game's step, runs in the logic step that completes a
game step, and there the game counts it: a count is always the whole part
of its time. A logic step that completes none draws a frame between the
last two game steps, at the clock's fraction, as `framerate=interpolation` does;
one that completes two or more (a step longer than the game's) runs the
game's step for each, one after the other. The game reads the controls
before each call of `flt_frame`, for its step, so a call starts with the
logic step that runs the game's and goes on through those that do not
(told ahead by the step's length), and the game's step has the controls as
fresh as the console's; with steps shorter than the game's each logic
step after the call's first reads them again for itself
([The player on the clock](#the-player-on-the-clock)). So at any step
length what is not converted is still the console's, state for state, and
a system can move from the game's step to the logic's steps one at a
time, each checked against the 30 a second game. Three things follow for
what is converted:

- a count the game sets (a phase or a stage begun: `flt_phase_time = 0`)
  is set in the game's step, which ends the clock's fraction past a whole
  time; in the next logic step its time is the value plus that fraction,
  so a test for the value itself (`count == 0`) belongs with what sets it;
- the fraction is the frame's, not each count's: paused, the counts stand
  and the fraction goes on, as the game's frames do, and what is converted
  does not run;
- a time is at `n` in the step that holds it, up to one logic step before
  the game's step that reads `count == n` runs: within a 30th of a second
  of the console's time either way.

`framerate=deltatime` ([settings](settings.md)) turns it on: the step's length
is then the time the display's frame took
([below](#the-displays-own-steps)), a half under `--fast`, and whatever a
development build's `--logic-dt` says ([releases](release.md)). With
`framerate=console`, the default, each of the game's frames is a logic step
of 1 on the same clock, so converted code asks it the same way.

### What the clock runs

A system is moved from the game's step to the logic's by a replacement of
its function ([Replacing game code](#replacing-game-code)) in two parts:
the port's code that does, at a time, what the game's test of a count led
to, and a wrapper that keeps the game's step from doing it again.

`src/game/timed.c` tells the first part when. The game's step reads a
count `c` and does what belongs to the time `c`; it runs in the last of
the logic steps that cover `c` to `c + 1`, and the time `c` lies in the
first, the one `alphaville_clock_crossed` is true in. Around each logic
step's frame (`timed_before`, `timed_after` in the port's `flt_main.c`) it
opens the whole time each of the three counts is at in the step:

- in a logic step that completes no game step, before its frame is drawn;
- in one that completes a game step and holds the next whole time too
  (steps that do not divide the game's: 5/24), after the game's step;
- with steps of 1, never: the time lies in the logic step that runs the
  game's step, which does it in its own place and order, as on the
  console. That is why a conversion leaves the 30 a second game as it
  was, state for state.

The converted code asks `alphaville_timed_crossed(count, n)` and
`alphaville_timed_every(count, period, offset)`, the game's `count == n`
and `(count + offset) % period == 0` for the time open. A time opened is
marked served; the wrapper asks `alphaville_timed_served` when the game's
step reads that count and shows the game something that makes its own
test lead nowhere. A time not opened (the game was paused, or set the
count in its step, which leaves the clock a fraction past it) is left to
the game's step, so everything is done once.

The game's HUD is not part of its step: it runs as each frame is drawn
(`hud_frame`), reads the counts the step has just come to, and counts its
own timers a frame at a time, testing `sys_paused` for most. Its times are
therefore already in the logic step that completes them, and what needs
care is the frames between, drawn as when paused: there a count stands,
so what is at a count would be done on each, and a timer that does not
heed the pause runs once a frame drawn.

| System | Bellissima's tag | Was | Now |
|---|---|---|---|
| The player's track for the debriefing (`tgt_frame`, `ai_script.c`) | `PERFRAME(every)`: every 120 steps of the mode's count | logged in the game's step that reads the count, up to a game step after its time | logged in the logic step that holds the time (`alphaville_track_timed`); the game's `tgt_frame` is shown a log with no room when its step reads a count served. The place logged is the one at its time, a step's move short of the console's, which logs it after its step's move: a cell off on the debriefing's map when that move crosses one (once in the campaign, mission 22) |
| The radio's times (`hud_phase_events`, `hud_msg.c`) | `PERFRAME(timer)`: the banners, calls and queued messages at a step of the phase's or the stage's count; the holds of a message's and an alarm's priority and the wait for an alarm's second sound, a frame at a time | in each frame between, what is at a count done again, and the holds counted down: at 144 a second a message's hold of 30 steps over after 6, an alarm's second sound after 4 steps, not 18 | a frame between is shown counts nothing is at and holds that do not run; the frame of the logic step that completes the game step does it once |
| The HUD's tones (`snd_play`, `font_print.c`) | `PERFRAME(timer)`: the seeker's and the warning's tones, started when a timer of the HUD's is at a count | started again by each frame between, the timer standing as when paused, each time on a voice picked anew | a frame between starts no sound |

The last two hold for `framerate=interpolation` with the console's logic too,
whose frames between are the same.

Not converted, and why: the countdowns the game's step sets and steps
itself (an actor's state, a maneuver's hold, the gun's cycle, a message's
time on the screen) begin and end on the game's steps until what sets
them is converted, and with the amounts per step they belong to (the
first of those are below); the
periods by which each actor aims or looks again (`count + its number`)
feed its steering, an amount per step; the smoke and explosions made
every so many steps draw their places from the BIOS's random numbers,
which the whole step shares, so the order of the draws is the game's
state; what is at step 0 of a count belongs with what sets it; and a
blink (`count & 8`) or a limit (`count < 0x3C`) reads the whole part of
the count's time, which is the count.

### Amounts per step

What the game moves, it moves by an amount per step (`PERFRAME(step)`): a
place by its velocity, an angle by its rate, an age by its step. On the
clock, a thing moves in each logic step by that step's share of the
amount, `dt` times it, and what it has moved within a game step is a
fraction the game's record, whole units at whole steps, cannot hold.
`src/game/fine.c` keeps it beside the record: each value of a thing
converted, in the game's units with its fraction, at the *fine time*, the
time up to which those things have been stepped.

The game's step still decides what hits, what ends and what is made, and
the amounts of the next step, so a game step is run in three parts (the
port's `flt_update`, `src/game/replace/dat00/plr_flight_fine.inc`):

1. the things move up to the whole time, by what is left of the game
   step;
2. the game's own step runs on its records, as on the console;
3. each thing is seated at its record, with the amount of the step that
   begins, and moves on by what the logic step holds past the whole time
   (a twenty-fourth of a game step, at 144 a second, in one step of
   five).

A logic step that completes no game step moves each thing by `dt` of its
amount (`alphaville_fine_logic`, before its frame is drawn). Where an
amount is the same all through a game step, the thing has arrived at the
whole time exactly where the game's step then puts its record: the port
counts the arrivals and those that were off, and the game's state at
every game step is the console's, because it is still the game's. An
amount the game itself changes each step is a gain: gravity adds 0x744 to
a debris piece's fall after each step, so the fine velocity rises through
the step and is the game's at its middle, the piece falls along the
parabola through the game's places, and arrives on them. A value the game
wraps (an angle) goes on unwrapped here; one it holds at a limit (a fade
at 0) is held.

| What | Bellissima's tag | Its amounts per step |
|---|---|---|
| A gun round (`flt_update`, `plr_flight.c`) | `PERFRAME(step)`, `PERFRAME(timer)` | its place by its velocity (0x100000 ahead and its aircraft's), its age by 1; at its life it stands for the step that removes it |
| A missile (`flt_update`) | `PERFRAME(step)`, `PERFRAME(timer)` | its place by the velocity of the step that begins and its angles by that step's turn (at most 7 angle units an axis while it homes), its age by 1. The turn and the velocity are the game's decision for the step, worked out ahead when the thing is seated, with the game's own functions on a copy of the missile |
| A debris piece (`fx_debris_update`, `fx_spawn.c`) | `PERFRAME(step)`, `PERFRAME(timer)` | its place by its velocity, gravity a gain of 0x744 on the fall; its two angles by its spin (0x20 to 0x80 by its slot, 0x40); its life by its rate |
| A sprite of smoke or an explosion (`fx_sprite_update`, `fx_spawn.c`) | `PERFRAME(step)` | its age by its step (the picture shown, a new one each 0x100), its fade by its step down to 0, and for smoke its drift (0x2000, 0x8000 up, 0x2000) and its radius by its growth; the player's shadow is not one of these |

The ages and the life are those things' own counts of steps. Each begins
on a game step, so the times the game tests them at (a round's life and
the steps it can hit for, a missile's life and the steps it homes for, a
piece's end) are whole times, where the game's step tests them; between,
the count goes on with the clock and keeps its fraction.

A missile arrives where the game's step puts it unless that step changes
what it homes on before it moves it (its target shot down by the gun, or
brought back, in the same step): it is then seated where the game put
it, off by less than a step's turn. None was in the tests' flights.

A missile's step that hits ends with no missile: the game tests the hit
before it moves it (its target nearer than it flies in a step, and dead
ahead), removes it after, and makes the explosion where the target was
as the step began (the missiles are stepped before the actors move). The
seat tells such a step ahead with the same test, on the copy, and steps
the missile toward that place instead of along its velocity, so that the
frames between draw it closing in to meet the explosion, not flying on
past its target for the rest of the step: in mission 25's combat the
last frame before the explosion drew it 0.94 of the step's closing from
its target with half steps, 1.47 with 5/24, beyond it; now 0.43 and
0.57, short of the explosion's place, from which the target moves on
(`tests/aim.py` prints the hits).

**Drawn from the fine state.** The values of the last game step and more
are kept by time. While the player's aircraft is on the clock (the
flight, with logic steps shorter than the game's: [below](#the-player-on-the-clock))
the camera is where the logic has it, and a frame draws each of these
things where its fine state is now. While the camera and the aircraft
are placed between their last two poses (a replay, the phases the player
does not fly in, the console's logic with frames drawn between) the
picture is a game step behind the logic, and a frame draws each of them
where its own fine state was a game step before the fine time. Either
way its record is given those values for the
drawing (a smoke sprite's corners too, from its age and its radius as
the game works them out) and the game's are put back after, as the poses
are. A thing made in the last game step is drawn where it was made. So
the frames between no longer place the missiles and the rounds between
two poses, and the debris, the smoke and the explosions, which stood for
a game step before, move, turn, fade and change pictures with the frames.
With the console's logic and `framerate=interpolation` the clock's steps are
the game's, the state kept is that of the game's steps, and the same code
places the things between the last two. Paused, nothing is stepped or
placed. The replay after a mission and the title's demo step the sprites
and the debris with the game's same functions, a recorded frame each game
step (`demo_replay_load_frame`), and those two kinds are stepped and
drawn there the same way; a recording's rounds and missiles, loaded with
their places alone, are still found in the frame before and placed
between ([The frame](#the-frame)).

Collisions stay on the game's steps: a round's swept test covers a game
step's path, a missile hits when its target is nearer than a game step's
flight. The puff of smoke a missile leaves each game step
(`PERFRAME(emit)`) and the rounds the gun makes by its accumulator are
still made in the game's step.

### The other actors on the clock

The other aircraft, the ground units and the ships (the actors in
`obj_table` past the player's, `ai_update`, `ai_steer.c`) are stepped as
the things above are, a decision on the game's step and a move shared
among the logic steps (`plr_flight_fine.inc`, the actors' part). Their
steps cannot be worked out ahead as a missile's is: an aircraft's
decision (`ai_fighter_step`, the evasive turns, the scripted paths, the
maneuvers of `mnv_steps.c`) plays sounds, makes missiles and rounds,
draws the BIOS's random numbers and writes the target records, so the
port does not run it on a copy. What it can tell ahead is what the game
does with the state the last step left:

- An aircraft (`ai_air_update`, `ai_air.c`) moves first (`obj_move`: its
  place by the velocity of the step before) and decides after. Its place
  at the next whole time is its record's and that velocity: exact, as a
  missile's. One a script moves besides (mission 27's that rise with no
  velocity) goes on by what the step before moved it past its velocity
  too.
- A ground unit or a ship (`ai_surface_update`) decides first and then
  moves along its heading by its speed, or is placed by its parent (a
  turret on its hull); a script moves some by other amounts (the
  mission 11 units that rise). Its step is taken as the one before's:
  its velocity's x and z while it has a speed, else how its place
  changed in the last step (none past 0x100000, a cut: a unit put
  somewhere else), and a part's as its parent's and its own move from
  the parent in the step before.
- The attitude goes on by the turn of the step before (the angles' change
  the short way). The step's own turn is the decision of the game's step
  at the whole time, so the attitude arrives off by how much the turn
  changed: the maneuvers ease their rates by 2 a step and some change
  them on every other step, a few angle units, at most some 20 over the
  campaign's flights. What it is off is given back over the game step
  that follows, in the drawing (the record is seated at the game's
  value, the frame adds the difference by the part of the game step
  still to come), so no frame jumps by it.

The map's objects carried by an actor (a ship's superstructure, the
parts of a base: `flags & 0xFF` names the actor, `flt_update` places
them by its place and yaw each step) are shifted by as much as their
actor is for the frame, and put back after. An actor asleep (out of the
range its kind wakes at), dead or made in the last step is drawn as its
record has it.

At the whole times the port counts the places and the attitudes that
arrived and those that were off (`--trace-fine`, the summary at the
quit). Over the `fine` tests' flight (mission 4, 144 a second) 27449
places arrived and 1 was off, and the attitudes were off by at most 7
angle units; a survey of every mission's first ten seconds of flight at
60 a second found the places arriving but for the scripted ones above,
the attitudes off by 2 to 8 units in most, 22 at most. The `fine` and
`others` tests hold the places to 2% off and the attitudes to 40 units.
The game's own step, run on the records, is the console's, so the
game's state stays the console's at every game step.

Their periods and countdowns stay on the game's steps: the period by
which an aircraft works out its bearing to the player again
(`ai_air.c`, `ai_steer.c`), a maneuver's hold of its bank and its legs
(`hold_count`, `step_timer`, `mnv_steps.c`, `ai_orders.c`), a falling
aircraft's smoke, fire and blasts every so many steps of its count and
the fall's length (`ai_orders.c`), all tagged `PERFRAME(every)` or
`PERFRAME(timer)` in Bellissima. Each decides, on the step that reads
it, what the actor does next, and what it decides is drawn at the
logic's time by the actor's move shared among the logic steps, or as a
sprite made then and stepped in finer units; so where a period ends
shows within the game step its time lies in, as the console shows it,
and what follows it moves with the display. On the clock they would
decide at the logic step that holds the time, the actor's state at the
game step then no longer the console's (the decisions draw the BIOS's
random numbers, which the whole step shares, and write the target
records), and nothing drawn would move otherwise.

### The player on the clock

The player's step is the one the game cannot work out ahead: it reads the
controls. In `flt_update`, while the player flies (the flight's phase 1),
in this order:

1. `plr_update_attitude`: the controls move the three control rates
   (`ctl_pitch`, `ctl_roll`, `ctl_yaw`: `plr_steer_2axis` or `_3axis`,
   each toward the stick's value by the aircraft's amounts a step; a
   missile's hit kicks them once); the path's turn of the step is the
   rates `>> 8`, in whole angle units, plus what the roll adds from two
   tables; `plr_throttle` moves the speed word by the aircraft's gain,
   loss or drift, the pitch adds its own, and the speed is the word
   `>> 9`; under the height's least speed the aircraft stalls (a flag,
   which changes the next step's branch).
2. `plr_update_matrices`: `mat_rotate_local` turns the path's matrix by
   the step's turn and makes it orthonormal again, the angles are read
   back from it, and the velocity is the speed along its nose. Stalled,
   and with the simple controls, the attitude is three angles instead,
   stepped as angles, and the matrices are made from them.
3. The gun and the missiles leave from the place the step began at, by
   the matrices just made.
4. `plr_update_ground`: the place moves by the velocity (`obj_move`),
   then the ground's height, the ceiling and the crash are tested there.

Before the player flies (the phase 2, the mission's first seconds) the
step is the move alone.

**The controls each logic step.** With logic steps shorter than the
game's, `logic_run` reads the controls (`pad_read`) before every logic
step of the flight, not only before the one that runs the game's step:
the analog axes and the buttons held are those of that logic step. What
the game counts by its reads stands in the reads between (the
vibration's pattern, the buttons' auto-repeat, the hold for the target
view, the rumble's frames: counts of game steps), and a button newly
pressed in a logic step that runs no game step (`pad_pressed`: a missile
fired, a target picked, the pause) is kept for the game's next step, so
a press shorter than a game step is not lost.

**The game's step, shared among the logic steps**
(`src/game/replace/dat00/plr_flight_player.inc`). The port does not
write the flight model again. For each logic step it runs the game's own
`plr_update_attitude` and `plr_update_matrices` on the player's record
as the last game step left it, with the controls as read then: what they
leave is what the game would do in a whole game step with those
controls. The logic step takes its share, its length in game steps: that
share of the change of each amount (the control rates, the speed word,
the nozzles' levels), of the turn (the same axis and that share of the
angle: `src/game/turn.c` keeps a rotation as a quaternion in doubles,
which neither drifts nor rounds a share of an angle unit away) and of
the move (that share of the velocity). The record is put back, so
between two game steps it holds what the last one left, as the records
of everything else do, and the game's step, the missiles that home on
the player and the other aircraft read the whole steps' places as on the
console.

The game's step is the last share of each game step: its functions run in
their place in `flt_update`, with the controls of the logic step that
runs it.

- If every share of the game step was the same, what the game's
  functions leave is the step's result, bit for bit the console's. That
  is so whenever the controls did not change within the game step, and
  always with steps of 1, where the game's step is the only share: the
  gate holds as before (`logic-N`, `campaign-logic`).
- Otherwise the record is given the shares' sum: each amount and the
  attitude each share's part of the way, the place moved by each share's
  velocity for its time. What is not an amount comes from the last
  share, the newest controls: the stall, the count of steps the rudder
  is held at its limit, the turn the record keeps of the step. The gun
  and the missiles still leave from the place the step began at, and
  `plr_update_ground` moves the record to where the shares' moves come
  to and tests the ground there.
- What cannot be shared is left to the game's step whole, as on the
  console: a missile's hit, whose kick of the control rates is given
  once (`PERFRAME(pulse)`); a game step whose shares were of two kinds
  (the stall begun or ended by a change of the controls, the phase
  changed); one in which an attitude kept as angles flipped over the
  vertical.

The part of a logic step past a whole time (5/24: a twenty-fourth to
four) belongs to the game step that begins, but is stepped with what the
logic step had: the controls read before the whole time, and, the game's
frame's HUD not having run yet, the last game step's distance of the
target from the sight, which `plr_steer_2axis` eases the controls by.
When the next share finds either changed, that part is stepped again
with what it finds: every share of a game step has controls read within
it and the HUD's last, as the game's step has, and a change of the
controls that falls on a game step is the same in all its shares.

**What differs from the console's logic, and by how much.** The
console's step takes the controls it reads at its end for the whole
step; the logic steps take them each for its own time. A change of the
controls within a game step therefore gives that step part of what each
of the two controls would: the two games differ, from that step on, by
at most what one game step of the controls makes, for each change, of
the turn (the aircraft's turn a step, some 30 angle units at the roll's
fastest), the speed (a step's gain) and the move; a difference of
heading then carries the places apart with the distance flown. Over the
`player` tests' flight (17 seconds, some forty changes of the controls,
rolls, pulls, the rudder, the throttle and the brake) the aircraft at
every game step is within 30 angle units (2.6 degrees) of the console's
logic's, its speed within 0.4%, its place within 5.1 game steps of its
flight (a sixth of a second); the tests hold it to 64 units, 2% and 12
steps. The rest of the game follows from the aircraft's place, as it
does from a player's hand: the same flight's rounds leave from a place a
little other, a target comes under the sight a few steps sooner or
later (which eases the controls: the two flights can part by more for
some steps, and come together again), so the game's state is the
console's up to the first such game step and its own after (the runs say
the step at their quit). A change of the controls that falls on a game
step is the same in every share of it, at any step length, and the game
stays the console's: the `logic`, `events` and `fine` tests run so
(`--pad-steps`), state for state.

**What the player's step decides stays on the game's steps**: the gun's
rounds and their rate (the accumulator, the ammunition a step the
trigger is held), the missiles fired (a press kept for the game's step),
the view's buttons, the lock and the target picked (the HUD, as the game
step's frame is drawn), the ground, the ceiling and the crash tested
where the game step's move ends, damage and the hit's kick, the stall
(the last share's), the engine's note (set by each share).

**Drawn from the logic.** While the shares are stepped, a frame gives
the player's record the aircraft as the logic has it now
(`alphaville_player_place`: the amounts, the place and the attitude from
the shares so far, the matrices from the quaternion, the angles with
what their whole units drop for the sky), and the game's own are put
back after, as the poses are. The camera follows it: `cam_follow`'s part
of placing the camera runs again from the records as placed for the
frame (`alphaville_camera_place`, `fx_spawn.c`), with the aircraft's own
matrices in the cockpit and behind it, which hold a finer turn than the
angles the game builds the camera's from; the look's turn and the target
view's share go on by the logic step (a third of the way a game step is
two thirds kept to the step's power). So the aircraft and the camera
move in every frame from the logic, at the time the logic has come to,
not a game step behind between two poses, and the things stepped in
finer units and the other actors are drawn at that time too. The
update's HUD still runs with the game step's own records.

**The views after the flight.** Where the player's step is not shared
but the flight goes on (the view circling the aircraft when the mission
is won, the crash, the landing, the end's view; with logic steps shorter
than the game's) the frames still draw the logic's time: the aircraft,
its shadow, the camera and the scroll of the ground are placed ahead of
their last pose, along the way from the one before by the part of the
game step the logic has stepped past it (`alphaville_poses_ahead`,
`poses_place` with a share past 4096), and everything stepped on the
clock is drawn at the logic's time as in the flight. So going from the
flight to a crash or to the won view the picture goes on, with no step
back. Where the game's next step does not go on the same way (an
aircraft that stood begins to roll, the circling view eases its turn),
the camera and the aircraft are a little off where the step puts them,
by the change of their move in a step; that is given back over the game
step that follows, as the actors' turns are. A cut of the view (the
camera's mode, its target or its place changed by a cut's length) is
not placed ahead, and its frame shows the newest poses. The replay
after a mission and the title's demo are drawn at the logic's time too
([below](#the-replays-and-the-demo)). With the console's logic or logic
steps of 1 or longer the frames place the aircraft and the camera
between their poses as before.

**Latency.** With the console's logic a push of the stick shows in the
frame of the game step that reads it: 33 ms after the read, and the
read up to 33 ms after the push. With logic steps of 5/24 the first
logic step after the push reads it and its frame shows the aircraft's
answer, that share of the game step's turn. The `player` tests measure,
from the script's time of a push to the end of the logic step whose
frame shows it: 53.7 ms at 30 a second (47.7 to 59.7), 25.9 ms at 60
and 12.0 ms at 144 (10.6 to 13.8), by the game's time; the display's own
delay comes on top of each.

### The replays and the demo

The replay after a mission and the title's demo are recordings: each
game step loads a recorded frame (`demo_replay_load_frame`: the
player's aircraft, the other actors, the missiles, the rounds, the
smoke, the explosions and the debris) and places the camera by the
replay's view (`demo_replay_camera`: circling the aircraft, fixed, or
by its attitude). With logic steps shorter than the game's the port
reads the next recorded frame ahead (`recorded_next`, the port's
`flt_main.c`): it parses its records as the loader does, places the
player's aircraft and runs the replay's camera on a copy of what they
change (the player's record, the camera, the view, the circling view's
angle, the scratchpad and the coprocessor's matrices), then puts
everything back. Each frame between is placed toward that next frame by
the part of the game step the logic has come to, so the replay shows
the logic's time, not a game step behind; the smoke, the explosions and
the debris are stepped in finer units as in the flight. When the game's
step loads the frame, it is checked against what was read ahead (the
player, the camera, the replay's frame and the scroll): with half steps
in mission 1's replay all 625 frames loaded were as read. Where the
recording loops or the view cuts, no next frame is read and the frame
shows the newest, as at the start. The game's state is the console's
at every game step: nothing read ahead is kept.

### The aim

The HUD's lock and the gun's lead mark count frames drawn, not game
steps. `hud_draw_seeker` moves the seeker toward the target and counts
the lock's and the tone's timers on every frame drawn while not paused,
the frames between, drawn with `sys_paused` 2, included: at 144 a
second the lock came five times as fast, and the player's target the
game reads with it was no longer the console's (missions 5, 13, 25, 26
and 28 to 31 left the console's state). Each frame between now puts the
seeker, the lock, its timers, the tone and the player's target back
after it is drawn (`alphaville_hud_lock_keep`, the port's
`hud_targets.c`).

`hud_gun_lead` keeps the point ahead of the player's aircraft in a ring
of 24, one each frame drawn while not paused, and shows the entry as old
as a round's flight to the target. With frames between the ring ran
faster than the game's steps and the mark showed an entry too young: at
a whole time up to 345 pixels from the console's mark with half steps,
1251 with 5/24. The port's `hud_gun_lead` (`hud_draw.c`) lets a frame
between keep no entry, so the ring is the game steps', and with the
player's aircraft on the clock shows the entry placed toward the next
by the frame's part of the game step, projected from the aircraft as the
frame draws it; a game step's frame drawn past its whole time (steps
that do not divide the game's) does the same. The `aim` tests hold the
mark at every whole time to the console's, to the pixel, and between to
within 2 pixels and 0.12 of its move in the step (it is within the 2);
the first target box to the console's within 0.05 of a pixel at the
whole times and within a quarter of a pixel between (below); and each missile, as the frames
draw it and its target, no further from the target than at the game's
steps around, nor nearer than the two come on their steps' lines
([testing](testing.md)). A hit's kick turns the player's aircraft at
once in the game's step (`plr_update_attitude`, actor flag 0x1000), as
on the console, and the mark jumps with it: mission 4's combat at 5/24
had the mark half its step's move from the console's frames for the
step before such a kick, which the frames between could not know of.
The step is left to the game's (`player_whole`, the port's
`plr_flight_player.inc`, which logs it with `--log aim`) and the tests
leave it out, as they leave out a mark off the screen.

A target box is drawn at the game's whole pixel plus the part of a pixel
by which the scene's projection of its target differs
(`markers_part`, `hud_targets.c`), when the box is the game's projection
of it: the game projects from the camera's whole angles, the scene from
its finer turn, and in the frames between, or near the screen's edges,
the two can be more than a pixel and a half apart. That was taken for
another projection (a box held at the side), and the box dropped to its
whole pixel: in mission 1's combat with half steps 12 frames between
drew it 1.9 pixels from where the console's two frames place it. A box
is now known to be the game's projection by projecting its target again
from the whole angles, and keeps its part however far: within 0.04 of a
pixel in those frames.

### The display's own steps

With `framerate=deltatime` on a display, each logic step is as long as the
display's last frame took: the time since the last was taken, measured
once a logic step, at the end of the step before, by `alphaville_frame_step`
(`src/game/frame.c`), and made a step by `alphaville_clock_frame`
(`src/game/clock.c`), the same for a measured time and for a development
build's given ones (`--logic-dt display:...`, [releases](release.md)):

- a frame within a tenth of the display's period is one frame of it,
  30 over its rate exactly (5/24 at 144 a second, 2/11 at 165), counted
  in parts of 1/(64 × rate) of a game step, so that the steps add up to game
  steps exactly over a whole number of frames, and the swap's wait,
  which comes back a little early or late, does not add up to a frame
  more or less now and then;
- any other is its time in those parts, 1/1920 of the display's frame: frames dropped (two or
  three of the display's), a display whose rate varies, vertical sync
  off;
- one longer than a game step and up to four is a game step: the most a
  frame steps the logic, so a display or a computer slower than 30
  frames a second slows the game, as the console's long frames did,
  and a hitch never makes the game run several steps at once to catch
  up (no spiral of death: a frame's work never grows with the time
  behind);
- one longer than four game steps (the window moved or dragged, which
  stops the program on some systems; the first frame) is one frame of
  the display's, the rest let go;
- one shorter than a 32nd of a game step (a frame that took no time) is
  a 32nd, and a frame that took less than 2 ms is first held to 2 (500
  frames a second), so that a game step has at most 32 logic steps.

When the display's rate changes (the window dragged to another display)
the clock puts its fraction in the new display's parts, rounded up but
short of the next whole time: it never goes back, so no time is crossed
twice and none is passed over.

**The gate.** The game reads the controls and steps its sound once for
each call of its frame (`flt_run`), so a call of `flt_frame` is to hold
exactly one game step: it begins with the logic step that completes one
and ends before the next that will (`logic_run`). With steps of one
length that is known ahead; the display's next step is not, so it is
taken at the end of each logic step, once its frame is shown, and the
gate asks whether that step will complete a game step. (Before, the gate
asked with the step just run: over the `logic-display-144` test's flight
64 calls ran no game step and 66 ran two, the second with the controls
read as for a frame between, where the console's step reads them
itself.) A call's first step that would complete none, the flight's
first (the clock where the last flight left it), ends at the next whole
time. The `logic-display` tests count the calls that ran no game step:
none.

A step of a whole game step (a hitch, capped) is on the clock as the
shorter ones are: the player's aircraft, the camera and the things
stepped in finer units go on from where the logic was, and the frame
shows the logic's time (before, such a step left the clock's drawing
and drew the poses a game step behind for that frame, a step back in the
picture at each hitch). Paused, the logic steps go on, the counts stand
and nothing converted runs, as above; with the settings menu open the
game is given nothing ([Settings during play](#settings-during-play))
and the steps go on. A change of `framerate` waits for a
whole time, as before.

**What it measures.** The `logic-display` tests fly mission 1 with a
jittered 144 a second (most frames on time, one in eight early or late
by up to some half a period, frames dropped, hitches of 45 to 105 ms, runs of frames
that took no time, waits of half a second; the pause; the settings
menu) and mission 4's combat with the display changed every 10 seconds
between 60, 165, 120 and 144, the scripts' lines at the game's steps,
against the console's logic: the same game at every game step, each
game step in a call of its own, the clock's times within a game step of
the console's, and the clock at the game's steps when the steps are
added up (25 seconds of mission 1: 3419 logic steps, 2892 frames on
time, 447 measured, 11 capped, 66 the shortest, 3 waits). With the
player's script, whose controls change between the game's steps, the
aircraft stays within the bounds of the `player` tests and a push of the
stick shows 9 ms later (1.7 to 12.9) against 54 with the console's
logic (`player-display`). A development build's `--log display` prints
each frame's time as taken, so a playtest's frames can be played back
under `--fast` (`--logic-dt display:R:FILE`, [releases](release.md)).

**On the web** a frame is shown, and the player's input taken, only when
the program gives the browser its turn. The game's VSync gives it when
it waits (PsyCross's wait for the vertical blank sleeps); a paced frame
(`framerate=deltatime`) does not wait there, and a
browser's swap does not wait for the display, so the flight ran its
frames back to back and the page froze: in Chrome, from the moment
either setting took effect, no frame of the page's own was drawn and no
input or other message was answered for as long as the flight lasted
(the game ran on, 2422 logic steps in 30 seconds, unseen). A paced frame
shown now waits for the browser's next frame (`requestAnimationFrame`,
`src/game/frame.c`), which comes at the display's rate: in Chrome on a
120 Hz display the page drew 120 frames a second as before and answered
at once, the game's frames 8 to 17 ms apart. The browser does not say
the display's rate, so it is taken as 60 and each frame's time is
measured (frames on time at 60 a second; at 120 each a measured step of
about a quarter of a game step). Chrome without a window (headless) gives
a page no frames at all while it waits so, so the web is checked in a
window.

## Sound

The game has its own sound driver over the SDK's libspu: it uploads its
sound bank to sound memory, keys voices on with a pitch, volumes and an
envelope, and reads their key states back each frame to free them. PsyCross
plays them: on the fork its SPU is software mixed into SDL's audio (in
place of its OpenAL backend, which could not be used: OpenAL Soft is LGPL),
24 voices of ADPCM with loops, pitch, the ADSR envelope and the key states
libspu reports, at the SPU's 44100 Hz. Reverb and noise are not done; the
game uses no reverb.

**Resampling.** A voice plays its sample at its pitch: a counter steps by
the pitch each output sample (1000h is the sample's own rate, and anything
above 3FFFh steps by 4000h), its bits 12 and up the sample it is at, the
rest the place between. The game's sounds play at pitches of 01F1h to
083Ch (5,400 to 22,700 samples a second; the menus' at 0800h), none
faster than the output. How the samples about that place
make the output is the setting `resample` ([settings](settings.md)),
PsyCross's `PsyX_SPU_SetResample`:

- `console`, the console's SPU: its 4-point Gaussian interpolation, the
  four latest samples weighted by a table of 512 entries at the counter's
  bits 4 to 11, each product shifted right by 15 on its own, as the public
  hardware documentation gives the formula and the table
  ([psx-spx](https://psx-spx.github.io/), "SPU ADPCM Pitch"; the table
  written from it, not from an emulator). The `unit` test works each output
  out on its own from that description, for samples at eight pitches, and
  finds the mixer's the same to the bit. Its output lies between the
  second and third latest samples; it softens what is high in a sound (at
  a quarter of the sound's rate by 3.3 dB, at a third by 5.9) and leaves
  its copies above (images) some 20 to 46 dB down.
- `linear`, 0.5's and earlier: between those two samples, a straight line. Less soft
  (1.4 to 3.3 dB), but its images only 10 to 27 dB down: the harsh edge
  of high sounds.
- `sinc`: a windowed sinc (a Kaiser window, 32 samples wide, its cutoff at
  0.45 of the sound's rate, wider and lower for a voice faster than the
  output), at the same place: flat to the top of each sound, its images 80
  to 110 dB down. Its taps come from a table of 256 places between two
  samples; with 8 voices it takes 13 ms of a core for a second of sound
  (an Apple M1), the Gaussian 6.

Music and the movies' sound reach the SPU's CD input at 37,800 samples a
second (XA), which the console's CD decoder takes to 44,100 by a filter of
its own, seven tables of 29 taps, one for each of the seven samples it
puts out for every six (the documentation's "zigzag" interpolation).
`console` does that (its tables sum to some 7400h of 8000h, so the music is
0.9 dB quieter than with the others; XA at 18,900, which the
documentation does not cover and the game does not use, goes in at
37,800, each sample twice); `linear` draws lines between samples, 3 dB
down at 12 kHz and its images up to 13 dB down; `sinc` the same sinc.
A change of `resample` takes effect at the next sample mixed. With the
disc, `sound-linear` and `sound-sinc` compare a flight's sound with each
against the console's, by its levels in bands of frequency
([testing](testing.md)); `--audio-out FILE.wav` in a development build
writes what the SPU puts out ([releases](release.md#what-the-sound-puts-out---audio-out)).

Music and speech are XA streams: ADPCM sectors interleaved eight channels
deep in `ACE2.STP`, which the console's drive plays by itself while the
game's loader (`cd_loader.c`) steers it with commands, counts the
vertical blanks until the stream's end, and sets its volume and fades
through `CdMix` and the SPU's CD input. The port replaces the loader's
drive side in the game program (`src/game/replace/dat00/cd_loader.c`): a
stream starts at once, and `src/game/music.c` reads its sectors from the
image each vertical blank (file number, channel and length from the game's
own request), decodes them (PsyCross's `PsyX_XA_DecodeSector`) and queues
the sound on the SPU's CD input, a little ahead of what plays. PsyCross's
mixer applies `CdMix` and the SPU's CD volume to it, so the game's levels,
fades and mutes work as they did. A stream that follows another, as a loop
does, follows without the gap of the drive's seek.

`-DALPHAVILLE_SOUND_LOG=ON` builds a test's ears: a line of the sound's
levels (voices and CD input) once a second.

## Movies

The four movies (the intro and the endings) are in `ACE2.STP` too, as
streams of 320x160 frames, 30 a second, with XA sound in every eighth
sector. Bellissima's
movie player is the SDK's sample: the drive streams the file into a ring
buffer, the MDEC decodes 24-bit slices that a callback uploads, and the
display is pointed at them in 24-bit mode. The port replaces its loop
(`src/game/replace/dat01/movie.c`): `src/game/movie.c` reads the sectors
from the image by the drive's clock (150 a second, counted in vertical
blanks), queues the sound a fifth of a second ahead of the pictures, and
hands over each frame's bitstream when its last sector is due; the loop
decodes it with PsyCross's MDEC (software on the fork: the bitstream's
versions 2 and 3, the inverse transform, 15 or 24 bits a pixel) to 24 bits
and draws it centred, as the console showed it. Video memory, which
PsyCross draws from at 15 bits a pixel, is not used for the pictures:
`src/game/movie.c` puts each in two textures of the host's in true colour
(`PsyX_CreateRGBATexture`, `PsyX_UpdateRGBATexture` on the fork), a half
each since texture coordinates are bytes, with a margin of two texels of
the picture's own about each half for the `movies` filters, which the loop draws with
PsyCross's texture packet (`DR_PSYX_TEX`) in front of its two quads. What
ends a movie is the game's: its last frame, the watchdog's time limit, or
Start.

## Resolution

The fork draws a frame to a render target the window's size, for the
display area shown ([The frame](#the-frame)): the display and the [wide
view](#widescreen)'s room at the scale that fills the window, so that the
picture is the window's pixels one for one; a 1280x960 window draws at four
times the console's resolution, a 1920x1080 one at four and a half. (Until
0.5 the target was all of video memory at a whole scale, the smallest that
gave the window a pixel for each line, shown smaller: eleven million pixels
at 1280x960, five times the window's, and 44 million at 2560x1920; [what
that cost](native-3d.md#frame-cost).) Where the scale is not whole, what is
drawn is placed a 256th of a pixel right and down, so that no edge at a
whole pixel of the console's falls on the middle of a pixel of the window:
the GL there takes the texel past a sprite's edge (a bright row under the
radar's label at 1000x750). A drawing area's scissor is rounded as every
rectangle of video memory is in the target, so that it meets the polygons'
edges at every scale. Textures stay the console's, read texel by texel.

**Sub-pixel vertices.** The geometry coprocessor projects a vertex to whole
pixels, and the game puts those into its polygons; at four times the
resolution each corner still lands on the console's grid, so edges step
and polygons wobble as the camera moves. The fork's coprocessor also
projects each vertex without rounding and keeps where it fell, for the
frame and the one before, in a table under its whole-pixel position. When
a polygon is drawn, each corner found in the table is drawn where it
fell. Near the camera the coprocessor's rounding (it drops the point's
and the depth's fractions before it divides) can put the whole pixel more
than one from where the vertex falls: within that bound it is still the
same vertex, so the near ground's and buildings' polygons keep all their
corners. Things often meet at a whole pixel (a building's base on the
ground, the sky's edge on the horizon, four cells of the ground at a
corner of the grid): the table keeps each one's vertex there with the
thing it belongs to, which the port names as it draws
(`PsyX_Trace_Object`: the sky's parts, each cell of the ground, the
buildings, the models), and a polygon takes, at each corner, its own
thing's vertex, else one of its own kind's, else the one whose depth goes
with its other corners. Taking whichever was projected last put a corner,
on some frames, at another thing's vertex: up to a pixel away, its
texture leaning with that thing's depth. Polygons that share a corner find
the same entry, so they still meet; a corner the game placed itself (the
instruments, drawn flat) is not in the table and stays where the game put
it.

Some of what the game projects it rounds before the coprocessor sees it,
and the port gives the fork what it dropped (`src/game/replace/dat00/flt_main.c`).
The ground's cells, the buildings, and the missiles and actors drawn as
models are placed from the camera's place rounded to their units: the port
works the translation out again and gives it
(`PsyX_GTE_SetPreciseTranslation`) for the projections that follow, until
the game sets another (with `vertices=native` the ground, the buildings
and the models are not projected at all: [meshes](#resolution), below).
For the models it lists, before the game's
`obj_draw_all`, those it will draw and in what order, by the game's own
tests, and gives each its translation only when it is within the
roundings of the game's. Each cell is bent by the earth's curve at its
middle, so two cells put a corner they share a fraction of a pixel apart:
the port gives the fork its own place for each vertex instead
(`PsyX_GTE_SetPreciseVertex`), each bent by the curve at its own place.
The sky is drawn flat, from the camera's angles and height rounded to
pixels: the port works its corners out again and puts them in the table
itself (`PsyX_Subpixel_Place`), with no depth, so a wide view still
widens it as a flat shape. In mission 1's flight
over nine in ten of the polygon corners drawn are found (the `subpixel`
test, [testing](testing.md)). The table is keyed by value, not by the
primitive's address, because the game projects into a scratch buffer and
copies the results into its polygons. `vertices=console` in the settings
turns it off ([settings](settings.md)).

**The motion trace.** The fork can write what it draws, frame by frame:
each polygon, line and sprite of the display's lists, its texture, whether
it is in perspective, and its corners where they are drawn, each with the
vertex it was drawn at (the thing's kind, the thing, and the vertex's
number in it). The port names the kinds and the lists (`src/game/game.c`,
by `src/platform/trace.c`) and notes each frame's place between the
game's. `--trace-motion` writes it
to a file as it goes ([releases](release.md)); `trace=on` keeps the last
600 frames for F9 to write ([settings](settings.md)). `tools/motion.py`
follows each polygon from frame to frame by its vertices, and lists the
ones that move unevenly, take another thing's vertex, or go in and out of
perspective; with `--texels`, it follows places in the textures, by the
textures' coordinates the trace keeps for each corner, whatever polygon
draws them, and lists those that jump as their polygons change; nothing in
it, or in the fork's trace, is the game's own.

**Textures in perspective.** The console interpolates a polygon's texture
coordinates and colours across the screen, without depth, so a texture
slides and bends on a large polygon seen up close. The table also keeps
each vertex's depth, and a polygon whose corners all have theirs is drawn
with its position scaled by the depth in the vertex shader: the same place
once the GPU divides it out, and its texture and colours interpolated in
perspective. A polygon with a corner the table lacks is drawn as the
console draws it; were that a near polygon on some frames and not others,
its texture would flicker between the two, so few have part of their
corners (under 1% over the demo's low flight over the city, the
`subpixel-near` test). In mission 1's flight over nine in ten polygons are drawn
in perspective. `perspective=off` turns it off.

**Meshes.** The fork can also be given polygons in 3D and draw them as a
modern game's (`PsyX_Mesh_*`, `PsyX_public.h`; the [plan](native-3d.md)
for the world drawn so). A mesh is triangles and quads with their corners
in the camera's space, as the coprocessor has them after its rotation and
translation and before it divides (x right, y down, z forward), in
floating point. Each polygon carries what the console's polygon it stands
for does: its GPU code (`POLY_F3` to `POLY_GT4`, with the bits for
semi-transparency and for a texture unlit), its texture page and palette,
and each corner's colour and place in the texture.

```c
PsyX_MeshVertex v[4];            /* x y z, r g b, u v, the vertex's number */
PsyX_Mesh_Begin(packet);         /* a DR_PSYX_MESH in the game's packets */
PsyX_Mesh_Add(0x3C, tpage, clut, v);   /* any number of polygons */
PsyX_Mesh_End();
addPrim(ot + depth, packet);     /* drawn at this place in the table */
```

`PsyX_Mesh_Polygon(packet, code, tpage, clut, v)` is the three calls for a
mesh of one polygon, for what the game sorts polygon by polygon.

A mesh also takes what the console draws as a line between two projected
points or a tile at one: `PsyX_Mesh_Line(code, v, width)` (two ends, the
code `LINE_F2`'s or `LINE_G2`'s) and `PsyX_Mesh_Point(code, v, size)` (one
corner, the code `TILE`'s), with the polygons and in the order added. Their
ends are in the camera's space; a line is cut at the near plane, and both
are projected without the rounding and drawn flat, as wide in the console's
pixels at every depth as asked (1 for the console's line and `TILE_1`, at
the render target's scale): a line that wide across its longer way on the
screen and half as much past each end, the console's line's shape about
the ends' places; a point a square about its place.

- **The order is the ordering table's.** The game links the mesh's packet
  where the polygons would have gone. The packet is a tag and two words
  that only the fork reads (code `0xB3`; a GPU dump leaves it out); the
  polygons are kept by the fork, in a buffer of the scene's, so nothing of
  them needs an address a tag's 24 bits reach. When the table is drawn the
  polygons join the stream of vertices at the packet's place, between the
  console's primitives before and after it. The buffer holds the scene the
  mesh was begun in and the next one; a packet drawn later draws nothing
  (`PsyX_Mesh_Counts` counts those).
- **The projection is the coprocessor's**: its screen distance (H) and
  centre (OFX, OFY) as they are when the mesh is begun, or the game's own
  (`PsyX_Mesh_SetProjection`). A vertex is handed to the GPU undivided:
  its place on the screen times its depth, and the depth. Divided, that is
  where the coprocessor's projection of the vertex falls, without the
  rounding to a pixel; no table of vertices is looked up.
- **The GPU clips.** A polygon reaching past the screen's edges or behind
  the camera is cut there (at the near plane, depth 1 unless
  `PsyX_Mesh_SetNear` says otherwise), not dropped; its texture and
  colours are interpolated in perspective. Nothing is culled by its facing
  or sorted by depth: the game still leaves out what faces away and
  chooses the table's entries, and a mesh covers whatever was drawn before
  it, unless the game asks for the meshes' depth test (`PsyX_Mesh_Depth`,
  below). (The render target has a depth buffer, PGXP's, and the fork's GL
  tested it for every opaque polygon; the console's are all at one depth,
  so only meshes, whose vertices have theirs for the clipping, ever failed
  it, wherever a polygon had been drawn before: the test is now PGXP's
  alone.)
- **The drawing environment is the packet's**: the drawing area's offset
  and clip as they are when the packet is drawn, the display's two
  buffers, an anchor or a moved set the packet is in, a
  [wide view](#widescreen)'s margins, the render target's scale. A
  textured polygon sets the texture page for what follows, as the
  console's does.
- **The motion trace** writes a mesh's polygons as the console's they
  stand for, in perspective, each corner where its vertex falls on the
  screen and with its vertex's id: the object named when the mesh was
  begun (`PsyX_Trace_Object`) and the number the vertex carries, so
  `tools/motion.py` follows them as before. A corner behind the camera is
  written where its line through the camera meets the screen's plane, with
  its depth, negative: a place on the polygon is still its corners'
  weighed by their depths, which is how the tool finds where the part
  before the near plane is drawn. A line and a point are written as the
  console's, with their ends' ids and depths.

Given the same vertices, a mesh and the coprocessor's polygons are drawn
at the same places: within the hundredth of a pixel the trace is written
to, and one pixel in ten thousand of a picture at four times the console's
resolution differs (the `mesh` and `mesh-gpu` tests,
[testing](testing.md)). A frame of 4000 quads takes the host a quarter of
a millisecond to build and parse as meshes, where projecting them and
finding their vertices again takes a millisecond and a half (an Apple M1).

**The ground as meshes** (`vertices=native`, the default;
[settings](settings.md), the [plan](native-3d.md)). The port's
`map_draw_rows`, `map_draw_rows_high` and `map_draw_objs` keep the game's
loops over the cells and the map's objects (the buildings and the like)
and its tests of their distance, and give each model's faces to the fork
as meshes instead of projecting them
(`src/game/replace/dat00/flt_main_ground.inc`):

- **The places** are worked out in floating point from the camera's place
  without the game's roundings (to half a unit, then to two; the height to
  two), as the sub-pixel table's are: a cell's vertex bent by the earth's
  curve at its own place, an object placed and bent as a whole and turned
  by its own rotation. The vertices are the model's near list, in quarter
  units, at every distance (the far list is the same points rounded to
  units), and go to the fork in units.
- **The faces are the game's**, by its own rules worked out on the floats:
  a face is drawn when the camera is on the side of its plane its first
  three corners run clockwise from (the game's test of their pixels, which
  also holds for a face that reaches behind the camera); its entry in the
  ordering table is its farthest corner's depth over 16, none at entry 0
  nor, for a far cell, from 0x880; past entry 0x780 a far face has the
  neutral colour and its palette's faded copy, a step every 16 entries,
  and a far quad of level 4 is fanned in four, each piece faded by its own
  depth; with `mipmapping=console` a far face with the flag for it has its
  second, half-size set of texture places, and with `on` (the default) or
  `off` its first at every distance (below). Each face is a mesh of its own, linked at its
  entry in the order the game adds its polygons, so what covers what is
  unchanged with `depthbuffer=off`, and decided by the depths with the default.
- **Nothing is cut.** The game cuts a near face in four, up to four times
  as it comes closer, each cut's texture places halved and rounded down;
  here it is drawn whole with its own. The cuts do one more thing: each
  puts the quad's middle half-way between its corners 0 and 3, in place
  and in the texture, so a quad cut again and again comes to the two
  triangles 0 1 3 and 0 3 2, where the GPU draws an uncut quad as 0 1 2
  and 1 2 3. For a flat quad whose texture lies evenly that is the same;
  for the others (in mission 12 one quad in eight drawn has its fourth
  corner more than four units off the plane of the first three, in the
  demo's mission some by 90, and some have its texture place 36 texels
  from where the first three put it) the game's ground changes shape and
  texture where the cuts begin. Here a quad the
  game cuts when near (its level above 0) is drawn as the two triangles of
  its cuts at every distance, and one it never cuts as the GPU's.
- **What the view leaves out** is found by its four planes through the
  camera, for a cell, an object and a face: before the camera that is the
  game's test of the pixels the vertices land on. The game's test also
  dropped what the coprocessor projected wrongly from behind the camera,
  a cell under the aircraft when low; those are now drawn, and the GPU
  clips them.

With `vertices=precise` or `console`, or `perspective=off` (a mesh is
always in perspective), the game's own functions draw the ground as
before. In the test's low flight the game's polygons shift their textures
by up to 2.4 pixels where they are cut, and in a hilly mission by up to
11.5; as meshes no place in a texture jumps (the `texels` tests,
[testing](testing.md)). It is also less work: over the 30 seconds of that
flight, on an Apple M1 at 1280x960, the ground and the buildings take 0.05
ms a frame to give as meshes, where projecting and cutting them takes 0.7,
and the fork parses the frame's tables in 0.07 ms, where finding the
vertices again takes it 0.17; over the demo's city, 0.1 ms a frame for 2.2.
(The whole frame, with the game's update and the GPU's drawing, takes 5 to
7 ms there either way.)

**The models as meshes** (`vertices=native` too). The port's
`mdl_draw_ft`, `mdl_draw_gt` and `mdl_draw_lit` give the faces of every
model `obj_draw_all` draws to the fork the same way: the missiles and the
actors, far (a colour a face) and near (a colour a corner), and the parts
of the player's aircraft seen from behind, lit
(`src/game/replace/dat00/flt_main_models.inc`). `obj_draw_all` itself is
the game's: it finds what to draw, chooses each thing's model by its
distance and sets the coprocessor's rotation and translation for it.

- **The places.** A model's vertices are turned by the coprocessor's
  rotation as the game has set it (the camera's times the model's own)
  and moved by a translation worked out again without the game's
  roundings: for a missile or an actor its place less the camera's, with
  their fractions, bent by the earth's curve as the game bends it and
  turned by the camera, as the sub-pixel table is given it; for a part of
  the aircraft behind the camera, the body's place less the part's offset
  turned by the controls' deflection, which the game's
  `obj_set_part_trans` rounds to a quarter unit. With the view turned by
  the look ([Input](#input)), rotation and translation are turned into
  the view's in floating point; the game's polygons take that turn
  through the coprocessor's matrices, rounded. A near model's vertices
  are in quarter units; the mesh's are in units.
- **The faces are the game's**: one drawn when the camera is on the side
  of its plane its first three corners run clockwise from, tested in 3D
  (the game's test of the corners' whole pixels also drops a face whose
  three pixels fall in a line, most faces of a far model); its entry in
  the ordering table its farthest corner's whole depth over 16 units,
  none at entry 0 or from 0x880, in the order the game adds its polygons;
  nothing tested against the screen's edges, as in the game. With the
  view turned, the lit model's faces that face away are drawn from the
  back after its fronts, as before.
- **The colours are the game's**: a face's, a corner's, or for the lit
  model what the coprocessor's light makes of each corner's normal, still
  worked out by the coprocessor (its light matrix as `obj_draw_all` has
  set it, the normals turned round for a face's back).

A mesh's corner is where the coprocessor projected the same vertex, within
the trace's hundredth of a pixel, for the models placed in the world and
for the aircraft seen from behind with the view at rest, and the pictures
are alike (the `models-mesh` and `models-picture` tests,
[testing](testing.md)); what the meshes no longer do is in the
[plan](native-3d.md#the-models-done).

With `vertices=precise` or `console`, or `perspective=off`, the game's
own functions draw the models as before.

**The effects as meshes** (`vertices=native` too;
`src/game/replace/dat00/flt_main_effects.inc`). What else `obj_draw_all`
projects is given to the fork in the camera's space as well, each at the
ordering table's entry the game works out and in its order of adding:

- **the gun's rounds** (the game's `obj_draw_lines`): a line each, from
  the round's place to its tail;
- **the smoke, the explosions and the shadow** (`obj_draw_sprites`): a
  textured quad each, the four corners the game turns about the thing's
  place: to face the screen, upright to the horizon (the camera's roll
  undone), or, the shadow, flat on the world, turned with the aircraft.
  The near shadow, which the game cuts in four, is one quad;
- **the exhausts** of the aircraft seen from behind (`obj_draw_exhaust`):
  four see-through triangles about a point, one mesh, with the game's
  drawing mode's packet linked after it as before; with the view turned,
  turned into it as the aircraft's parts are;
- **the rain, the stars and the debris**, which `obj_draw_all` draws
  itself: the game's function runs with their counts at zero, and the
  port draws them after it, by its rules: the rain's lines one mesh at
  entry 2, the stars' points one at the last entry, a debris piece's
  triangle (seen from both sides) and the point at its first corner a
  mesh at the piece's entry.

Each thing's place less the camera's, with their fractions, is turned by
the camera's rotation; the game takes the offset in whole units (quarter
units within 1000 of the camera) and rounds it again once turned. What is
drawn is by the game's tests: a thing within its distance, at the entry
its whole depths give (a round's nearer end, a sprite's fourth corner or
the shadow's farthest, the farthest corner of an exhaust and of a debris
piece), none where the game draws none; colours, codes and texture words
are those of the game's packets. The gun's flash in the cockpit, which the
game places on the screen itself, stays its packet. In the motion trace
the effects are a group of their own, each line and polygon its thing's
by its slot. What the measures showed, and the one picture that differs
(a missile's smoke around the camera), is in the
[plan](native-3d.md#the-effects-done).

**The camera in floating point** (`src/game/replace/dat00/flt_main.c`,
`camera_float`). The game's camera is a matrix in 4096ths made of three
whole angles, 4096 to a turn; a step of an angle is 0.6 of a pixel. For the
meshes the port keeps the camera's rotation beside it, in doubles, made at
each update from what the game made its camera of: the player's attitude
(a matrix to 14 bits, with the expert controls), the direction between two
places (the cameras that look at something), or the whole angles; which,
it tells by the result's being the game's matrix within its roundings, so
that a camera it does not know is drawn as the game has it. The look's
free turn is turned in floating point too. Between two updates the
rotation is placed between theirs without being rounded. Behind an
aircraft the camera's place follows: the game's offset from the aircraft
turned by the rotation, not by the whole angles' matrix and rounded to
half a unit.

Nothing of the game's is changed for it. Each mesh's vertex is worked out
in the camera's space with the game's matrix and place, as before, and
then turned by the frame's fix: the rotation, world to camera, times the
inverse of the game's matrix, so that the result is exactly what the
rotation gives, and moved by the camera's shift (`camera_fix`). The
player's aircraft seen from behind, which the game draws at a set place in
the camera's space, stays there; with the look's view turned it is turned
about that place by what is between the game's camera's rotation and the
view's (`camera_attach`). The sky, drawn flat from the camera's angles,
is given the fractions the rotation has over the frame's whole angles, and
the target boxes (below) are placed by the same fix. A development build's
`--camera-game` draws with the game's camera, for the tests to compare.
What it showed is in the [plan](native-3d.md#the-camera-done).

**Filtering, smooth edges and dithering** are the fork's, each a call the
settings make (`src/game/config.c`, `src/platform/settings.c`). `PsyX_Mesh_SetFilter(1)`
(`bilinear=on`) filters the meshes' textures in the fragment shader:
the four texels about a pixel, each fetched from VRAM and looked up in its
palette, then weighed by nearness (bilinear); a texel the console does not
draw (all zero) has no weight, and whether the pixel is see-through is the
nearest texel's. Each vertex carries its polygon's rectangle of the
texture (the corners' own, less the last column and row, which the console
draws only at the very edge; `PsyX_Mesh_Rect` gives another) and no texel
is taken from outside it: textures lie side by side in VRAM, and a
neighbour's would otherwise show along the edges. Polygons that are not
meshes (the HUD, the text, the menus) are drawn as before.
`PsyX_SetScreenSamples(4)` (`msaa=on`) makes the screen's render
targets of multisampled renderbuffers; the texture the window is shown
from, and that the game's reads of its frame buffer come from, is their
resolved copy, brought up to date for the rectangle read. `PsyX_SetDither(0)`
(`dithering=off`) leaves out the pattern the shader adds to the polygons the
console dithers.

**Thin lines.** `PsyX_SetLineWidth(0.5)` (`thinlines=on`, in the flight and
the demo: `src/game/view.c`) draws the console's lines (the HUD's pitch
ladder, sight, radar, frames and marks) half a console's pixel wide, a
whole number of the window's pixels and at least one, where the console's
are a pixel wide at its scale: four of the window's at 1280x960. A line
lies in the console's pixels it covers: in their middle, or, for a
polyline of three or four points (the radar's frame is two, each a corner
of it), against the inside of the shape, its ends too, so that a box's
corners meet and its sides still touch what fills it (the radar's dark
square). The places of the lines are the game's; with `thinlines=off` they
are drawn as before.

**Filters for the 2D.** `pictures`, `text` and `movies` are filters of
the fork's: for the menus' 2D primitives of 16 texels or more each way,
for the narrower ones in the flight and the menus (the text), and for the
movies' textures (`PsyX_SetPictureFilter`, `PsyX_SetTextFilter`,
`PsyX_SetRGBAFilter`; [2D filters](filters.md)). `alphaville_view_frame`
gives the first two to the fork at the end of each frame, for the screen
the next is drawn in.

**Sharp 2D.** `PsyX_SetSharp2D(1)` (`sharpbilinear=on`) is for the scales
that are not whole ([what it does](native-3d.md#the-2d-sharp-at-every-window-size)).
When the fork makes the vertices of a textured rectangle, or of a textured
quad that is an upright rectangle of the screen and of its texture with no
corner from the coprocessor's table, drawn on screen from video memory, it
marks them and gives them the primitive's first and last texels (a quad's
corners at 0 and 16 are the texels 0 to 15). The fragment shader takes the
part of the texture the pixel covers, by how far the place in the texture
moves from this pixel to the next, kept within those texels; within one
texel it reads that one, and across two (four at a corner) it reads each
at its middle, through its palette, and weighs it by its share. What it
writes depends on how the primitive's split is blended, which the fork
tells the shader for each split: one that is not see-through is drawn by
its share, over what is behind it (the blend the meshes' averaged textures
use), the pixel's alpha left 1; one the console averages with the
background has its see-through texels at half their share; the modes that
add or subtract have the colour times the share. Each of the console's
blends is a straight line from the background to the texel's result, so
the pixel is what the console's blend gives for each texel, mixed by the
shares. A share under a 34th counts as none, so that a pixel whose side
lies on the line between two texels (every pixel, at a whole scale, give
or take the arithmetic) is one texel. Across or down, where the screen's
scale or the texel's size in pixels is within a 20th of whole, the shader
reads the nearest texel at the pixel's own place, exactly as it does
without the setting. A primitive drawn smaller than its texture is the
nearest texel too. The shader needs the derivatives (OpenGL 3, OpenGL
ES 3; `PsyX_Sharp2DAvailable`); `PsyX_Sharp2DCount` counts the primitives
marked, for `--log settings`.

**Far textures and depths** are the fork's too
([what they are for](native-3d.md#far-textures-and-depths-done)).
`PsyX_Mesh_SetAverage(1)` (`mipmapping=on`) mipmaps a mesh's texture where
it is drawn smaller than it is: each polygon's rectangle of the texture is
copied through its palette into a layer of an array texture with its
mipmaps, the share of its texels the console draws as each texel's alpha
([draw distance](draw-distance.md#the-meshes-mipmapped-copies)). The
fragment shader takes how far the place in the texture moves from a pixel
to the next, across and down, before anything is discarded; where either
is more than a texel it is the GPU's sampling of the copy (`textureGrad`;
with `bilinear=on` trilinear and anisotropic, else `GL_NEAREST_MIPMAP_LINEAR`
without anisotropy), the colour over the share and the fragment's
alpha the share, by which the pixel is blended over what is there (a blend
of its own, for polygons that are not see-through); else the console's
texel, filtered with `bilinear=on`. Every texel of VRAM is read as the
console's GPU reads it, by whole words (`texelFetch`). With `mipmapping=on`
or `off` the port gives a far face of the ground its first set of places in the texture, not the game's half-size copy
(`flt_main_ground.inc`). `PsyX_Mesh_Depth(mode, nearer)` (`depthbuffer=on`)
sets the depth test of what is added to meshes from then on: written,
tested only, or none. Depth-tested meshes are drawn in runs of their own
with the GL's test on; everything else, the console's packets and the
meshes that do not ask, with it off, and writes none. The depth is the
fragment's own, the logarithm of the vertex's distance times one less
`nearer`, and the buffer is cleared before the first such run of each
table drawn. What is tested only is held back and drawn, in its order,
when the next packet that is not a mesh comes, or at the table's end.
The port's choice of mode for each kind of thing is `ground_depth_mode`'s
(`flt_main_ground.inc`).

**Shading per pixel** (`pixellighting=on`). The console shades at corners:
the game has the coprocessor light a normal for each corner of the
player's aircraft seen from behind (`mdl_draw_lit`: its NCT and NCS), and
fades a far face of the ground by giving it one of 16 copies of its
palette, each a step nearer the fog's colour. The fork works both out in
the fragment shader, for the polygons that ask:

- `PsyX_Mesh_Normals(n)` gives the polygon added next its corners'
  normals; the fork reads the coprocessor's light as it is then (the light
  matrix, the colour matrix, the back colour) and keeps it with the
  polygon. The normals are interpolated across the polygon in perspective
  and made their own length again at each pixel (the corners' lengths
  interpolated, so a corner has its own), and the pixel's colour is NCS's
  formula on that normal: the light matrix times it, each of the three no
  less than 0 and no more than 0x7FFF; the back colour plus the colour
  matrix times those, 0 to 255; without the coprocessor's cuts to 4096ths
  and to whole colours. It takes the place of the corners' colours, which
  the game still gives (the coprocessor's), for the motion trace and for
  where the fork cannot shade so.
- `PsyX_Mesh_Fog(rgb, start, end, ease, cut)` fades the polygons added
  from then on into a colour by each pixel's depth (the reciprocal of the
  fragment's `w`, a mesh's vertex being homogeneous): `k`, the depth's
  part of the way from `start` to `end`, eased as `k + ease k (1 - k)`,
  is how far the pixel's colour, its texel times its colour, is on its way
  to the fog's; with `cut`, nothing is drawn from `end` on.

A polygon's light and fog are a record of the mesh's buffer, shared by
those that have the same; the polygons of one record are drawn in a run
with its values as the shader's uniforms, and a vertex says whether it is
lit and whether it is in the fog. Both need OpenGL 3 or OpenGL ES 3
(`PsyX_Mesh_ShadingAvailable`): on OpenGL ES 2 the calls do nothing, and
the port gives the corners' colours and the faded palettes as before.

The port (`model_light` in `flt_main_models.inc`, `ground_fog` in
`flt_main_ground.inc`) gives the lit model's normals as they are in the
model, the game's light being in the aircraft's axes already; and the
fog the game's palettes are faded by: from a depth of 0x7800 units (the
order table's entry 0x780, where the game's first step is) to 0x8800 (its
entry 0x880, from where the game draws no face), with the ease of the
game's copies, `k (2 - k)`, toward the fog's colour as the game rounds it
to the palettes' shades, cut at the end. A far face keeps its first
palette and its own colour (the game gives a faded face the neutral
colour, a jump of the whole face's shade where it begins to fade), is
not fanned in four, and is drawn, up to the fog's end, when its farthest
corner is past it. The setting is read for every cell and model given, so
it changes between two frames, as a row of the settings' table: its
apply function (`apply_geometry`, `src/game/config.c`) sets
`alphaville_shading_pixel` and nothing else.

**The target boxes between pixels.** The HUD's boxes are sprites at the
whole pixel a target's place lands on. The port's `hud_draw_markers` works
the same projection out without its roundings, with the camera's rotation
as the scene is drawn with (the meshes' in floating point, above), and tells the fork the part of a pixel between
the two for the box's packets (`PsyX_Nudge_Add(packet, dx, dy)`: a packet
drawn that much off its whole pixels, for the frame being built, as a
[moved set](#input) is): the box, its icon, its label and the range's
digits. With `vertices=console` they stay at whole pixels.

## Widescreen

Every screen is shown at its shape, centred in the window with black bars
where it does not fill it: the console's 4:3, or, in a flight, the
window's. In a window wider than 4:3 the fork adds a margin at each side of
the display, as many columns as fill the window's shape (54 in 16:9, 125 in
21:9, 267 in 32:9, 480 in 48:9); in one narrower, rows above and below it,
the display keeping the window's width, so the view is never narrower than
the console's (40 in a square window, 165 in 9:16). It widens the frame's
projection to take them in. The display's render target has room for them,
the window's width or height. The game projects the
flight with its centre at the display's, so what it projects past the
display's edges lands in the margins.

The game culls what lies wholly past the screen's edges by each polygon's
clip mask, against 0 and 320 across and 0 and 240 down. Bellissima writes
those edges as `DISP_CLIP_LEFT`, `DISP_CLIP_RIGHT`, `DISP_CLIP_TOP` and
`DISP_CLIP_BOTTOM` (its `docs/port.md`), and the prelude maps them to the
wide view's, past them by the margins (`src/game/view.c`). A flat shape the
game draws to an edge of the display and that has no projected corner, as
a backdrop, a fade or the frame's fill with the background colour (a
drawing environment's `isbg`), is widened to the margin's edge. The instruments are drawn where the game puts them,
around the console's 320 columns in the middle.

The wide view is on in the flight and in the demo after the title, which
flies a mission (Bellissima's `sys_mode` 4 and 5), and in the title's and
the briefings' screens (`sys_mode` 2 and 3, below). The boot program's
logos and the movies keep 4:3, with black bars, as their pictures are
4:3 and their backgrounds black. `widescreen=off` in the settings keeps
every screen at 4:3 ([settings](settings.md)), with black bars at the
sides of a wide window and above and below a tall one: the same drawing as
before the menus had a wide view (the `menus-wide-*` tests).

**The menus.** The title's and the briefings' screens are laid out for the
console's 320 columns and 480 rows, interlaced. Their 3D (the briefing
room, the hangar, the aircraft, the maps, the title's sky) is projected
with its centre at the display's, as the flight's, so it fills the margins
the same way. Their 2D stays at the console's place and proportions in
the middle: with `PsyX_SetWideKeep2D` the fork fills the margins with the
background colour each frame, and a 2D primitive that reaches past the
display's edges, with no projected corner, is cut at them as the console
cuts it, so text and pictures laid out to slide in from off the screen
still enter at its edge. A flat line or shape the game draws to an edge
of the display (the debriefing's rules, a panel's backdrop, a fade) is
widened to the margin's edge, as in the flight, along a side it spans 8
pixels or more: a thin bar at the display's edge (ADJUST SCREEN's column
at x 319) stays a bar. A quad textured from a single texel is a plain
fill, widened as one (the title's bottom strip). The game's own culls at
the console's screen are widened where they would leave the margins
empty (`src/game/replace/dat00/win_anim.c`, `title_main.c`):

| Screen | What it has | In a wide view |
|---|---|---|
| The boot program's logos, NOW LOADING | 2D on black | 4:3, black bars |
| The movies (the opening, the ending) | 4:3 pictures on black | 4:3, black bars |
| The title's first screen, LOAD, OPTION, GAME CONFIG, KEY CONFIG, ANALOG ADJUST, the save screens | 2D (and the controller's model) on black | the margins black, the 2D in the middle |
| ADJUST SCREEN | a green frame, a grid of thin bars and colour bars | the frame's fill widened to the edges, the bars in the middle; in a tall window the rows above the frame's top (2 rows down) black |
| The title's menu | the logo and the menu over a sky of projected tiles, the clouds in 2D strips at the top, a plain strip at the bottom | the sky to the window's edges: the game culls a tile past 0 to 320 across, the port past the margins (`title_project_tile`); the bottom strip widened; the clouds' strips, which repeat every 255 pixels, drawn on into the margins at the game's scroll from packets of the port's own (`title_draw_tiles`) |
| FREE MISSION, the model viewer | the list or the aircraft over black | the margins black, the 3D projected into them |
| The briefing room | the room in 3D, the text over it | the room to the window's edges |
| The mission select and the briefing's map, the Arsenal, Data and System tabs | the map in 3D, a grid of lines over it | the map to the edges; the grid's lines past the console's screen kept for the margins (`menu_line_update`: the game culls them with unsigned compares at 320 by 480, the port at the margins); past the grid's outer lines, which reach 80 past each side of the console's screen, the port draws more at the grid's spacing from packets of its own, to the margins' edges (21:9 and wider) |
| The briefing's terrain | the ground's cells in 3D, green wire lines | the terrain to the edges, as far as its own cells reach; the lines are projected and kept |
| The hangar, the aircraft select | the hangar and the aircraft in 3D, the panels and bars in 2D | the hangar to the edges; the panels' rules widened; the stat bars, their frame and labels as long as the console's, at its left edge with `hud=center`, at the window's with `hud=edges` (`acsel_draw_gauges`, below) |
| The debriefing, the rank, a new aircraft | 2D on black, rules across the screen | the rules widened to the edges, the rest in the middle |
| The loading screen | 2D on black | the margins black |
| A mission failed | the flight's view (`sys_mode` 4) | the flight's wide view |
| The ending: MISSION ACCOMPLISHED over the clouds | the last flight's view (`sys_mode` 4) | the flight's wide view |
| The ending: the staff roll | 2D on black (`sys_mode` 3, 320 by 240) | the margins black, the text in the middle |

A tall window has the rows above and below in the same way. A development
build says, when the screen changes, the program, the game's mode, the
display's size and the margins (`view:`), and at `--quit` how many frames
the menus drew in a wide view and what was cut, widened and drawn past the
display (the `menus-wide-*` tests).

The two buffers the game draws in turn lie one above the other in video
memory, so a tall view's rows below the first would overlap the second's
top; each has a render target of its own, its margins and rows with it,
and a clear of one buffer clears its own margins and no other's.

**The world for a wider view.** The game also chooses what it draws for
the console's view, and Bellissima names those choices too (its
`docs/port.md`), which `src/game/view.c` widens with the margins:

- the ground the map draws is found from the view's corners and an outline
  that reaches the horizon a little past them (`MAP_VIEW_X`, `_Y`, `_Z`,
  `MAP_VIEW_YAW`). The outline is marked in a grid of 32 columns and 23
  rows of cells, which a wider outline runs past with the heading along x;
  so it widens only as far as the grid takes at every heading, about 37
  degrees to each side, which 21:9 fills. A development build tries every
  heading and says the largest box it marked (the `map-grid` test);
- in a wider window, past the ground's reach, the sky's haze below the
  horizon (`SKY_FOG_DEPTH`), deepened with the margin, takes the ground's
  place at the far sides, as distance does on the console;
- the band of clouds along the horizon has as many quads as the screen's
  diagonal needs, of 16 (`SKY_BAND_QUADS`; the console draws 4);
- the shaded band's and the haze's rows, which reach 205 of the console's
  pixels from the middle, are placed on along their own slope as far as
  the view's corners (`sky_row`, `PsyX_Subpixel_PlaceWide`), and the wide
  view leaves them there: moved straight out by the margins as other flat
  shapes are, a rolled band's rows turned toward level, off the clouds at
  the window's sides, and a row's end the roll brought inside the display
  showed in the margin;
- the sky's flat top, above the shaded band, reaches 400 of the console's
  pixels from the horizon, past the console's corners at any roll while
  the horizon is within 200 of the middle; past it is the clear colour. A
  tall view's rows, and a wide view's columns turned up by the roll, reach
  further, and the clear colour showed at the view's top as a flat ceiling
  over the sky, the more the further the horizon was below the middle
  (the nose up, or flying high). In a wide or tall view the top's far row
  is placed no nearer the horizon's middle than the view's corners
  (`sky_far`); the top is one colour, so only where it ends changes.

**The HUD at the edges.** With `hud=edges`, the HUD's corners keep to the
window's: the fuel at the top left, the radar and the map at the bottom
left, the damage display, the missiles and the time at the bottom right,
while the speed, the altitude, the heading and the sight stay in the
middle. Bellissima names the packet
ranges of those elements where its init functions allocate them
(`HUD_ANCHOR`, its `docs/port.md`); the prelude maps the form to the fork's
anchors (`src/game/view.c`), and the fork draws a packet in an anchored
range moved by the margins, with the drawing area it sets (the radar and the
map clip their contents to their squares) unless that area spans the
display. An area so moved is drawn on the screen, clipped there, though the
margins take it past the display's edges, where the console would take it
for one off the screen, rendered aside and copied into VRAM (the
`map-resize` test). Anchors are on only in a flight with a wide view's margins:
elsewhere that memory holds other things. Off, a range still keeps its
packets out of a moved set (the HUD's middle with the look keeps its
corners in place so, below), so the ranges are cleared when the flight
ends: the next screens' packets take over the heap, and the hangar's stat
bars, kept out of their set where a range was left, were drawn at the
console's place in the frames of one of the game's two buffers and placed
by the `hud` setting in the other's: with `hud=edges`, a flicker (in the
hangar before mission 3, the `menus-bars-later-*` tests).

The hangar's stat bars (Bellissima's `acsel_draw_gauges`, which the port
replaces in `src/game/replace/dat00/brief_main.c`) start at the console's left
edge, where a flat shape drawn to the display's edge would be widened to
the margins and the bars would run on past where the console's screen
ended them. Their quads, their frame's tiles and their labels' sprites,
those the call queued, are put in the fork's moved set
(`PsyX_Moved_Begin`, `src/game/view.c`) as the panel the HUD's corners
are: moved by the margin's columns to the left (and the rows down in a
tall window) with `hud=edges`, left at the console's place with
`hud=center`. A packet in the moved set or an anchor's range is drawn
where it is placed, moved or not: neither widened to the margins nor cut
at the display's edges (the `menus-wide-*` and `menus-bars-*` tests).

**The targets.** The HUD's list of targets (Bellissima's
`hud_update_targets`) takes a target whose projection is ahead and more
than 15 pixels in from each side of the console's screen (within 0x91
of its middle across and 0x69 up or down), and everything the HUD does
with targets goes by that list: the boxes, the targets the button goes
through, the player's target taken away after 0x1F frames off the
screen while an enemy is on it, the nearest picked when there is none,
the arrow toward a target off the screen, the "in range" message and the
radio's calls of where the target is. In a wide view the port's
`hud_update_targets` (`src/game/replace/dat00/hud_targets.c`) lists by
the wide view's limits instead, so a target in the margins can be on the
screen for all of these. With `retarget=original` the limits are the
console's share of the view, 145/160 of its half-width and 105/120 of
its half-height, as 0x91 and 0x69 are of 160 and 120: a target is
dropped as far from the window's edge, in proportion, as on the console
(20 pixels of the console's from the sides at 16:9, 40 at 32:9). With
`auto` and `manual` they are the margins' edges less the same 15 pixels.
The boxes the look adds go by the same limits; the arrow is left out for
a target in sight there that is too far for a box (past 0x88B8), as the
game leaves it out a few pixels inside the console's screen, the same
angle inside the wide one's limits. The list still holds the game's 14 at most. One use stays
the console's: the first enemy's distance from the screen's middle,
which eases the player's steering while an enemy is near the sight, is
measured over the console's 4:3 alone, so that the aircraft answers its
controls as on the console. With the console's screen, a 4:3 window or
`widescreen=off`, the game's function runs, whichever the setting, and
the game is the console's, state for state (the `retarget-wide` and
`retarget-original-wide` tests).

**The draw distance.** With `drawdistance=far` or `farther` the meshes are
given further out than the game draws ([draw distance](draw-distance.md)):
the port's `map_draw_rows`, `map_draw_rows_high` and `map_draw_objs` hand
over to loops of its own (`src/game/replace/dat00/flt_main_distance.inc`)
that try every cell and map object about the camera within the setting's
distance against the view, and the game's `obj_draw_all` is followed by
the actors and missiles it left out for theirs. The scene's order table
goes on in a table of the port's, linked in at the game's last entry when
`map_draw` begins a scene; the fog's depths, the largest depth and the
table's length are asked of one place (`distance_*`, `ground_fog_*`), so
at the console's distance every number is the game's. A cell or a map
object past the console's distance is one mesh of all its faces.

## Geometry

The game does its 3D with the geometry coprocessor, through the SDK's
inline macros (`gte_ldv3c`, `gte_rtpt`, `gte_nclip` and the rest) and a
few library calls. PsyCross's `inline_c.h` gives the macros the same
arguments over its own coprocessor in C, so the map, the models and the
instruments compile unchanged; the fork fixes the ones that differed from
the SDK's (`gte_ldsxy3` takes coordinates, not pointers to them).

The projected vertices, depths and clip masks are kept in the scratchpad
by the game's own layout (Bellissima's `Scratch3F24`), which
`SCRATCHPAD` maps to the port's buffer; the pointers it keeps there are
host pointers, so on a 64-bit host the layout, and the port's buffer, are
larger than the console's 1 KB ([64-bit hosts](#64-bit-hosts)).

## The disc

`src/platform/disc.c` finds the player's image and opens it as the console's CD
drive before the game starts: the image `--disc` names, which it remembers
in `alphaville.cfg` in SDL's folder for the user's settings
(`SDL_GetPrefPath`), else the one remembered; on the web, the files the
player chooses in the page, which the browser reads into Emscripten's
memory file system (nothing is uploaded). It then checks that the image is
Ace Combat 2, and which release: the volume name in the primary volume
descriptor (`ACECOMBAT2`), the program `SYSTEM.CNF` boots (`SLUS_004.04`,
`SCES_006.99`, `SCES_009.01`, `SCES_009.02`, `SLPS_008.30`) and, for Japan's
two pressings, which boot the same file, the volume's creation date
(1997-04-25 and 1997-07-10). That release is the one the game runs
([Every release in one binary](#every-release-in-one-binary)). Another
disc is refused with the reason.

PsyCross's CD library reads the image, with fixes on the fork: a cue
sheet's first data track, a `.bin` or `.iso` whose sector size (2352
bytes raw, 2048 without the headers) it tells from the first sector, or a
CHD image's first data track. A CHD image (MAME's compressed format) is
read through libchdr, a submodule pinned to a release (`extern/libchdr`,
built by `cmake/PsyCross.cmake` and compiled into PsyCross with
`USE_CHD`): the disc in hunks of frames, each a sector's 2352 bytes
and 96 of subchannel (zero when the image has none), which the library
decompresses a hunk at a time; PsyCross keeps the last hunk read. Raw
tracks (`MODE2_RAW`, `MODE1_RAW`) and tracks of 2048-byte sectors are
read, with or without subchannel, and a pregap stored in the image is
skipped.

**Files load at once.** The game loads its programs and the `ACE2.DAT`
entries through its CD queue and loader (`cd_queue.c`, `cd_loader.c`, a
copy in each program): a state machine of drive commands, their
interrupts, and one sector an interrupt at the drive's 150 a second. The
port replaces the queue's update, `cdq_update`
(`src/game/replace/cd_queue.inc`; [Replacing game code](#replacing-game-code)):
when a load is waiting it reads every file of the list straight from the
image (`alphaville_cd_load` in `src/game/cd.c`, over PsyCross's
`PsyX_CD_ReadSectors`, which reads sectors by number with no drive) and
calls the load's callback, all in one vertical blank. The game sees a load
that took one. Measured on the web build: from the start to the title,
without the intro, 8.5 s before and 5.4 s now (the 6.5 s of loading are
gone; what is left is mostly the boot program's two screens, which it
holds for a time of its own); from the aircraft selection to the mission,
3.2 s before and 0.1 s now.

**What is left of the drive** (PsyCross's, which imitates the console's):
nothing that waits. The streams are read from the image too
([Sound](#sound), [Movies](#movies)), so no command completes later, no
sector arrives by interrupt at the drive's pace, and the game's CD
callbacks are never installed; `src/game/cd.c` no longer adapts them, and
has `alphaville_cd_load` alone, which also maps the console addresses the
game reads programs to (0x80018000, 0x80160000) to the port's memory.
What the game still calls:

- `CdInit`, which opens the image, and `CdSearchFile`, which looks a file
  up in its directory;
- two small reads with the calls that finish at once (`CdControl`,
  `CdControlB`, `CdRead`, `CdReadSync`, and `CdSync` for a status that is
  always "complete"): the file table, and a program's header;
- `CdMix`, the volume of the disc's sound, which PsyCross's mixer applies;
- `CdReady`, a status the boot program's and the movie player's loaders
  ask for each vertical blank and do nothing with.

Bellissima's drive code is still compiled where a unit is replaced in
part (the loaders' command steps and callbacks, the movie sample's stream
functions); none of it runs.

The boot program's two title images come from the boot program on the disc
(`src/game/assets.c`): the build writes the addresses of `boot_image0`,
`boot_image1` and the symbol after them, from each release's symbol file,
into the table of releases (`cmake/Game.cmake`); the port reads the
release's boot program (`SLUS_004.04` and the like), takes the bytes at
those addresses from its program image and points the release's
`boot_images` at them.

## Input

The game reads its controllers once a frame (`pad_read`): it decodes what
the pad driver received from each port (`pad_decode_all`: a status, the
controller's kind, its buttons, its sticks) and turns the first port's
into actions through the controls the player chose in the game's
KEY CONFIG, a table for each kind of controller (digital pad, analog pad,
analog joystick, neGcon). The port replaces the decoding, in the game
program and the movie player: `src/platform/input.c` gives it what a
controller in the first port would have sent (its buttons, presets and
the port's own inputs registered by `src/game/controls.c`), made from the
host's keyboard and its first game controller (SDL's GameController, so
any controller SDL has a mapping for, the browser's on the web), and the
other ports are empty. The game's own controls and options stay as they
were.

The controller is analog while the game controller is the one played
with (a button pressed, or a stick or trigger moved past half way, last
on it, or it was just connected), its sticks the analog pad's: the game
flies on the left stick then; it is digital while the keyboard is. The
touch controls (`src/platform/touch.c`, [controls](controls.md#touch)) are
a third: shown while no game controller is connected, on a touch screen,
they read SDL's finger events from PsyCross's event hook, lay out a stick
and the console's buttons in the window's units, and give `input.c` the
bits of the buttons the fingers hold (by `controls.cfg`'s names) and the
stick as the left stick, analog while they were played with last; the
overlay draws them with Dear ImGui's draw list after the game's frame. The
buttons of both are pressed at all times. A controller connected while
the game runs is opened when SDL reports it (from the events PsyCross
reads each frame), and one disconnected is closed. Which keys and
controller inputs press which buttons is in `controls.cfg`, in the
player's folder beside `alphaville.cfg`, written with the modern preset's
([controls](controls.md)) when it is not there; `mode` there fixes the
kind of controller instead. A preset is a list of `controls.cfg`'s lines,
read before the file's own, which change what they name.

The game reads an analog throttle and rudder (`pad_axes[0]` and
`pad_axes[3]`, flagged in `pad_axis_mask`) only from the analog joystick;
the analog pad gives it the left stick alone. `pad_read` in the game
program's `pad_read.c` is replaced by the game's own followed by the game
controller's throttle and yaw (`controls.cfg`, the right stick by
default), set while they are out of their dead zone, so that the buttons
for both still work at rest. Pulled part way, the game sets the speed to
reach by the pull but steps toward it at the button's rate;
`plr_throttle` (`plr_flight.c`) is replaced, for the analog throttle
alone, by the game's step (`plr_speed_up`, `plr_speed_down`) times the
pull's share, toward the speed the pull asks; the same at a full pull.
`pad_set_act` in `pad_init.c` passes the
vibration the game sends the first port (the motor on or off, each frame,
on an analog pad) to the game controller: the share of the last eight
frames it was on is the strength, through SDL's rumble, or the browser's
Gamepad API on the web, where SDL has none.

The look and the target view ([controls](controls.md)) are the port's,
and turn only the view. `cam_follow` in `fx_spawn.c`, which puts the flight's
camera where it follows the aircraft each frame it is drawn, is replaced
by the game's own followed by the turn: the free look and look back as a
turn of the aircraft's attitude (the game's `mat_rotate_local`), the
camera behind the aircraft placed again for it; the target view as the
game's kill camera aims, from the angles to the target, then rolled as
the aircraft is (its up axis square to the view; leveled as the target
comes overhead, where the roll has no hold), blended
in and out over 12 frames (its direction along the shortest turn, its
place along the line between, both from the aircraft). The meshes'
camera in floating point is given both without the whole numbers: the
free look's turn with the fraction the logic's steps ease it to, and the
target view from the direction to the target, rolled and blended the
same way in floating point (`alphaville_look_target_turn`); the game's
matrix, which the GTE's path draws with, is the whole numbers' as before.
The game's
state never reads the camera, which the `look` test checks by the game's
state, frame by frame ([testing](testing.md)).

What the game draws from its own camera follows the turn. Behind the
aircraft, `obj_draw_all` (`flt_main.c`) draws the player's aircraft in the
camera's space, at a fixed place before it: its parts and exhaust
(`mdl_draw_lit`, `obj_draw_exhaust`, drawn only there) are drawn with the
GTE's rotation and translation taken from the game's camera's space into
the turned view's; and the faces facing away are drawn from their backs
too, in packets of the port's, so that the gaps the model has where the
game's camera never looks show its far side. That model is made for the
view from behind: parts that move with the controls, lit by the sun, and
no faces below or ahead. With `model=replay` ([settings](settings.md))
the aircraft behind it, turned or not, is drawn instead as the replays
draw it and as every other aircraft is, from its whole model in the
world, the camera taken for the game's own (`cam_mode` 0) for the call;
its exhaust, drawn only with the model behind it, after, as the game
draws it there. A model of the player's own for the aircraft
(`models/N.gltf`, `N.glb` or `N.obj` in the player's folder, read by
`src/game/models.c`, glTF through cgltf) is drawn in place of any of
these by the same function, `model_draw`, as one mesh fitted to the game
model's box ([models](models.md)). `hud_frame` (`hud_init.c`) is drawn from the game's
camera, so that the HUD picks and keeps targets as the game would; the
target boxes are projected again from the turned view
(`hud_draw_markers`, `hud_targets.c`), with a box added, drawn only, for
each target the game would list that the view shows and its camera does
not (in the wide view, past the console's sides, the view not turned
too); the radio's messages and the banners (`hud_msg.c`), and behind the
aircraft the speed and the altitude at the screen's sides
(`hud_draw_gauges`, `flt_init.c`), are kept where the game puts them; and
the packets the rest of the HUD
added to the ordering table (found by the table before and after it) are
moved where the turned view shows the way the game's camera looks, or not
drawn past 60 degrees, by PsyCross's `PsyX_Moved_Begin`, and the part of
a pixel further, the set's drawing areas with it (the tapes' clipping):
from the turn the frame's world is drawn with (the game's camera's
rotation and the turned view's, in floating point;
`alphaville_camera_view_turn` in `flt_main.c`), in every frame, a game
step's too ([refresh rate](refresh-rate.md#the-hud-and-the-look)); the
ranges the wide view anchors, the HUD's corners, stay at their whole
pixels. What the HUD places by its own angles at whole pixels, the
ladder's rungs and numbers, the tapes, the arrow toward a target, the
ring's pointer and the gun's lead mark, is drawn where the game's rule
puts it from the frame's angles and places in floating point, each corner
by `PsyX_Nudge_Corner` (`hud_draw.c`, `hud_targets.c`). The `look` test checks both by
the camera's log. The target view's button is
the game's next target action (pad bit 0x100, and the previous target's,
0x200), after KEY CONFIG: the replaced `pad_read` keeps it from the game
while it is held in flight, gives the game the press when it is let go
before the hold time, and otherwise turns the view to the target until it
is let go, the target the game had kept.

PsyCross still fills the buffers the game gave its pad driver, which the
game no longer reads.

## Settings during play

`src/platform/settings.c` has one table of the settings, the game's rows
(`src/game/config.c`) with the platform's own among them
([the platform and the game](#the-platform-and-the-game)): each one's
values (the first its default), its enhancement kind, when a change takes
effect, an apply function that puts the values in effect into the port and
PsyCross, and its help for the menu. At the start every apply function
runs once. A change during play (a key, the menu, a script's `set` line) is written
to `alphaville.cfg` and waits; the table keeps the value in effect apart
from the one saved, and puts a change in effect at a safe point of its
kind:

- between two frames (`alphaville_settings_frame`, from
  `alphaville_PutDispEnv` once the frame is shown and before the next is
  begun): all the graphics settings, `drawdistance`, `retarget` and `trace`. What they set is read
  while a frame is built or drawn (`retarget` as the HUD picks the target, hud_update_targets; PsyCross's sub-pixel vertices, its
  meshes' filtering and averaging, its sharp 2D, its dither, the screen's render target,
  made again with the samples `msaa` asks for at the next frame; the
  view's width, the HUD's anchors and lines, worked out each frame by
  `alphaville_view_frame`; the flags the game's replaced drawing reads for
  the ground, the models and the effects as meshes, their depths, the
  draw distance's scale and the player's whole model), so a frame is drawn
  with one set of them.
- at a step of the game's (`alphaville_settings_step`, from `frames_run`
  in `flt_main.c` at a call of the game's frame with no game step owed):
  `framerate`, which says how a call steps and draws. The
  logic's clock must be at a whole step of the game's for its fraction to
  mean the same to both (`framerate=console` takes each step as 1): with
  `framerate=deltatime` and a change waiting, the call's first logic step, the
  one that completes a game step, is cut to end exactly there, the call
  ends with it, and the next begins with the change in effect. The fine
  state ([amounts per step](#amounts-per-step)) is left as it is: at a
  whole step it is where the game's step put it. Mission 1 flown with
  `framerate` switched between `deltatime` and `console` four times on the game's time has every state digest
  and every count of things that arrived where the game's step put them
  (and of those off) the same as flown with `console` or `deltatime`
  throughout.

A setting the table marked as taking effect at the next start would be
saved and shown so in the menu; none is now. The `settings` test changes
every setting both ways during a flight and finds the game's state, step
for step, as without the changes ([testing](testing.md)).

The keys and the menu are `src/platform/overlay.cpp`, on Dear ImGui; the
menu's kinds and the Extras' rows are the game's (`src/game/game.c`,
`src/game/extras_menu.cpp`). PsyCross
gives the game two hooks: each SDL event as it reads it, before it handles
it (`g_cfg_eventHook`), and a call after the frame is drawn to the
window's framebuffer and before it is shown (`g_cfg_overlay`). The event
hook opens and closes the menu on its key (`controls.cfg`'s `key.menu` and
`pad.menu`, the system's Back, and the event `src/platform/input.c` sends
when `pad.menu`'s back+start has been held half a second, by the game's
clock), changes a setting on its key while the menu is closed, and
while it is open gives ImGui the keys, the mouse and text, which go no
further, and has `src/platform/input.c` give the game nothing (what is held as the
menu closes, or at the first read after, stays from the game until it is
let go). ImGui's SDL backend is given the game's controller at each frame
(`ImGui_ImplSDL2_SetGamepadMode`, manual), once nothing on it is held
since the menu opened, rather than opening the first one itself: its own
would miss a controller connected while the menu was closed. The overlay draws the
note of a setting changed by its key and the menu at the window's
resolution, ImGui's style scaled to the window's height; ImGui's OpenGL
backend keeps the GL's state as it found it. Until a note or the menu is
first shown ImGui is not started, and a frame with neither draws nothing,
so the pictures the tests take are the game's.

## The Extras

The level select and the model viewer ([extras](extras.md)) are asked
for by the menu and done by the game at the title, the one place the game
switches modes from without anything of a flight or the menus to undo.
`src/game/extras.c` is the host's side: the request
(`alphaville_extras_request`), the log's lines, and the viewer's turns
from the mouse (the overlay's event hook passes it the mouse's events
while the viewer shows a model and the menu is closed) and the right
stick (`alphaville_input_look`). The game's side replaces the title's
`title_screen_update` (`src/game/replace/dat00/title_screens.c`): after
the game's own frame of the title, at the top menu and not closing it
(`title_screen` 0, no wipe closing, the mode not ending), it takes a
waiting request, and otherwise says it is there
(`alphaville_extras_at_title`), which `alphaville_PutDispEnv` clears once
the frame, the menu drawn over it, is shown: the menu's buttons are
enabled only in the frames that said so.

A mission is started as the FREE MISSION list's states 1, 2 and 4 start
it: the game state's mission, stage, route, level and line-up, the free
mission's slot record (`title_free_slot`, which the menus then take for
the campaign's) and its flag (0x400), `save_slot_new_free_mission`, then
the title's mode ends for the menus (3) or, flown at once, for the flight
(4) with what the aircraft selection sets. The development build's
`--mission N` is the same start.

The save's progress. The shared record (`save_sys_rec`, the 0x360 bytes
saved once per card file) holds the progress over all games in its first
0x202 bytes (the missions reached and cleared, the best times, the
totals, the best rank, the aircraft's flights, the aircraft earned and the
unlocks) and the options after them. A free mission's flight and its
debriefing write the first: the mission cleared and its best time
(`debrief_commit_records`), the time played and the losses
(`debrief_add_time`), the aircraft's flights (the aircraft selection,
`menu_init_result_state`). The
card is written only by a player's choice: the campaign's SAVE
(`save_write_slot`) and the title's prompts (`save_merge_write`), both of
the record in memory. So a start the save has not reached copies those
bytes aside, and the title's first frame after it (`title_init_state`
has run; the mode comes back to the title only through it, the ending
included) puts them back before the game's frame and opens the top menu
in place of the FREE MISSION list (`title_screen` 0, and the title's
music as `title_init_state` starts it there). Everything between is the
game's own.

The viewer is opened as the OPTIONS list opens its MODEL DISPLAY: the
title's screen 3 (`opt_enter`, then options screen 4 with its first
frame to come, which allocates the viewer's buffer). Leaving its list
ends at options screen 0; the replacement then goes to the title's top
menu instead. Its turns are added to the game's angles (`viewer_rot`,
`viewer_rot_x`, the camera's distance) before the game's frame, which
adds the d-pad's. The viewer's load (`viewer_load`, save_card.c) is replaced:
Bellissima's waits for the load's callback in an empty loop, which on the
console the vertical blank's interrupt ends; PsyCross runs that interrupt
on a thread in real time, but under virtual time (`--fast`) and on the
web only when the game waits for a vertical blank, so the port's waits
with `VSync(0)`. With `vertices=native` its model is drawn as meshes:
`viewer_draw_model` (save_card.c) marks the drawing, and the menus' models
with a colour a corner (`mmdl_draw_gt`, brief_main.c) are given then as the
flight's are ([resolution](#resolution)). Elsewhere the menus' models stay
the game's packets: the hangar's aircraft, the dark ones beside it
(`mmdl_draw_dark`) and KEY CONFIG's controller. With `depthbuffer=on` each
packet their drawing queued is given to `PsyX_Depth_Add`, and PsyCross
draws it by the depths the GTE projected its corners at, tested per pixel
among the model's faces, rather than by the game's order of their middles,
in which two overlapping faces changed places from one update to the next
([refresh rate](refresh-rate.md)).

## Saves

The game keeps its progress in one file on the memory card in the first
port (`BASLUS-00404ACECMBT2` in the USA release, each release's under its
own name, [Every release in one binary](#every-release-in-one-binary); one block of 8 KB: the header with the icon,
the settings, the eight save slots and backups), which it reads and
writes through its card code: a card driver started with BIOS calls,
answering through events, and the BIOS's file calls on `bu00:`. The port
replaces that code at its lowest level, the `card_*` calls of each
program, and keeps all above it: the file's header, its checksums, the
retries, the statuses the menus show. The calls (`src/game/replace/card.inc`)
work on `src/platform/card.c`: a card is a folder of the player's folder (`card1`,
`card2`), always there and formatted, and each of its files a file of that
folder under its name, holding the bytes the game wrote, so a save is the
card's file as it would be on the console. A write goes to a new file
first, which then replaces the old.

The player's folder is SDL's for the user's settings (`SDL_GetPrefPath`,
`src/platform/prefs.c`). On the web it is in Emscripten's memory file system, which
a page loses when it closes: IDBFS is mounted on it when the page starts,
which reads back what was kept in the browser's IndexedDB, and each save
is kept there when it is written.

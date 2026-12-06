# Architecture

Alphaville follows the path other PlayStation decompilations took to native
ports (REDRIVER2 for *Driver 2*, the *Silent Hill* port): the game's own C,
compiled for the host against a reimplementation of Sony's SDK, rather than
an emulator or a recompiled binary.

## One source for the game

The game's code is Bellissima's C, used as a git submodule, not copied.
Bellissima keeps building the retail executables byte-identical; changes the
port needs that keep that true (types instead of raw offsets, no pointers
cast to `int`, names) are made there. Alphaville adds the platform under
that code and as few hooks into it as it can.

```
  game C (Bellissima: boot module, game program, movie player)
        │  calls Sony's SDK (libgpu, libgte, libspu, libcd, libetc, libapi)
        ▼
  PsyCross (submodule): the SDK reimplemented on SDL and OpenGL,
        │  with Psy-Q-compatible headers and a web build
        ▼
  Alphaville: what PsyCross does not cover, or what this game needs
    disc      → the player's disc image (.bin/.cue, .iso, .chd)
    programs  → the three programs linked as one, switched where the game
                called the BIOS
    memory    → the absolute addresses the game uses, mapped to host memory
    movies    → the movie decoder (MDEC) and streamed CD audio, if missing
    options   → an in-game settings and enhancements menu (Dear ImGui)
```

## Open-source parts, and how they are used

| Part | What for | License |
|---|---|---|
| [PsyCross](https://github.com/OpenDriver2/PsyCross) | the SDK on SDL and OpenGL: graphics, geometry (with precision correction), sound, CD, pads | MIT |
| [SDL](https://libsdl.org/) | windows, input, audio and files on every platform (through PsyCross) | zlib |
| [Dear ImGui](https://github.com/ocornut/imgui) | settings and enhancement menus, as most decomp ports have | MIT |
| [libchdr](https://github.com/rtissera/libchdr) | reading `.chd` disc images | BSD-3-Clause |
| [Emscripten](https://emscripten.org/) | the web build | MIT / UIUC |

Fixes to PsyCross that are not specific to this game go upstream as pull
requests; the submodule points at upstream or at a fork carrying only those
fixes. Each new dependency's license is checked before it is added: Alphaville is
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
  what makes polygons jitter at high resolution. PsyCross keeps a
  higher-precision copy of projected vertices (as the PGXP technique in
  emulators does) and the renderer uses it.
- **Memory:** the game reaches some memory by absolute address (the
  scratchpad, buffers below the programs, packs loaded at fixed places).
  The platform maps those addresses to host memory (`src/game/memory.c`).
  The first builds are 32-bit (x86, wasm32), which the game's code
  assumes; the 64-bit build follows the clean-up in Bellissima.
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
  too, as loading it from the disc did; until then each program runs once.
- **BIOS calls** (the stubs that jump into the BIOS's A0, B0 and C0 tables,
  in `save_card.c` and the programs' `libapi.c`): C functions. PsyCross has
  most of them, some as stubs that do nothing yet (the events the memory
  card code waits on are step 6). Those whose names the host has (`open`,
  `read`, `write`, `close`; Windows' `EnterCriticalSection` and
  `ExitCriticalSection`) and the card's other file calls are in
  `src/bios.c`; `src/bios.h`, included in the game's units, renames the
  calls to them. The memory card's files are kept in PsyCross's card images.
- **The SDK's own code** (Bellissima's `lib*.c` units: libgpu, libgte, libcd,
  libspu, libetc, libapi and the C library's printf): not built; PsyCross
  is the SDK, and the host's C library has printf.
- **Link tricks** (`commons.c`): its definitions only place the commons
  where the retail linker did. The port keeps the definitions and drops the
  placement (the section and alignment attributes, defined away in
  `src/game/prelude.h`). Its aliases (`ALIAS_AT`, a name for an offset into
  another variable) and the `__asm__` symbol names in a few units have no
  portable form: the prelude defines `__asm__` away, which leaves each of
  those names an object of its own, and `src/game/stubs.c` defines them.
  The game links, but what it keeps under those names is not where the
  code that uses the other name looks. Bellissima turns them into C (a
  member of a struct, or the variable and an offset), and each stub goes.

## Compiling the game

`cmake/Game.cmake` compiles the C of the three programs for the USA release
(`REGION_USA`): the boot program (Bellissima's `src/*.c`), the game program
(`src/dat00/`) and the movie player (`src/dat01/`), without the SDK's units
(`lib*.c`). `src/game/prelude.h` is forced into each unit before its first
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
is empty here (`src/game/assets/`): they are to be read from the player's
disc with the rest.

A 64-bit host compiles the game but does not link it, and `alphaville` is
the window alone there: one unit puts addresses in an `int` table, which a
64-bit compiler rejects, and the rest assumes 32-bit pointers too.

## Three programs, one executable

The retail programs were linked apart, so some names are defined in more
than one: each program links its own copy of the CD loader, the CD queue and
the memory card code, and each has a `main`. In one executable each needs a
name of its own, by a means that works the same with MSVC, GCC, Clang and
Emscripten, so not the linker's (symbol prefixes with `objcopy`, aliases,
weak symbols).

The build writes a header for each program, `game_renames.h`, of
`#define name program__name` lines (`boot__main`, `dat00__cdq_state`),
which the prelude includes last, so every unit of the program renames the
same names, in definitions and uses alike, and the SDK's headers before it
are untouched. The names are those in the symbol files of two programs or
more (Bellissima's `config/usa/symbol_addrs*.txt`) that neither the SDK
(PsyCross's headers) nor the host's C library has. A name only the C
defines, in two programs, is not in them: the link then fails on it, or,
for two commons, merges them.

No name is at the same address in two programs' symbol files, so none of
them is shared. The programs share memory by address instead: the game's
state at 0x80010000 and the file table at 0x80016800, through `FIXED_RAM`,
which maps both into the port's memory once for all three. The game
program and the movie player also read the file table's first word by the
name `D_80016800`; `src/game/memory.c` defines that name as the file table
itself, so it is one object with what `FIXED_RAM` reaches.

`src/game/programs.c` holds the programs' `main` functions by their new
names, with their entry points (`_start` in the symbol files), which is what
the EXEC record the game passes to `Exec` gives.

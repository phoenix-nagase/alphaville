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
  The platform maps those addresses to host memory. The first builds are
  32-bit (x86, wasm32), which the game's code assumes; the 64-bit build
  follows the clean-up in Bellissima.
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
  stack does not grow with each switch), which restores that program's
  initialised data, clears its cleared data, as loading it from the disc
  did, and calls its `main`.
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
  placement (the section and alignment attributes, which Bellissima makes
  empty outside its own build). Its aliases (`ALIAS_AT`, a name for an
  offset into another variable) and the `__asm__` symbol names in a few
  units have no portable form; Bellissima turns them into C (a member of a
  struct, or the variable and an offset) before the port compiles those
  units.

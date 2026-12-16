/* Forced into every unit of the game (cmake/Game.cmake), before the unit's
   own first line: what Bellissima's C needs to compile for the host instead
   of the console (docs/architecture.md, "Compiling the game").

   - PsyCross's SDK headers in place of Bellissima's include/psyq/ ones;
   - the forms Bellissima keeps for a host (its docs/port.md): SCRATCHPAD and
     FIXED_RAM mapped to memory the port allocates (memory.c), the heap's
     blocks counted at the console's sizes (ALPHAVILLE_HEAP_COUNTED), and the
     screen's edges for the flight's culling, DISP_CLIP_LEFT, DISP_CLIP_RIGHT,
     DISP_CLIP_TOP and DISP_CLIP_BOTTOM, to the wide view's, the world chosen for it
     (MAP_VIEW_*, SKY_BAND_*, SKY_FOG_DEPTH) to its width, and the HUD's
     side elements, HUD_ANCHOR, to its edges (view.c);
   - the forms only the matching build uses, defined away: INCLUDE_ASM, the
     section and alignment attributes, the assembler's symbol names;
   - the BIOS calls the port gives the game under other names (bios.h,
     programs.h), and the CD calls it adapts and the frame's end (cd.h, frame.h);
   - the program's own renames (game_renames.h, written by the build for
     each of the three programs);
   - last, the macros of the port's replacements of game code
     (replace/replace.h). */
#ifndef ALPHAVILLE_PRELUDE_H
#define ALPHAVILLE_PRELUDE_H

/* Bellissima's types.h and PsyCross's share the guard TYPES_H, so both are
   taken in here, Bellissima's first. Bellissima's psyq/ headers are then
   marked as already included by their guards: the forced include comes
   first, so none of them is ever read (dat00/structs.h and dat01/structs.h
   reach them as "../psyq/...", which no include path could redirect).
   Bellissima's libapi.h is the exception, kept: the game declares some of
   the SDK's calls in its own headers, and one of them (SendPAD) as
   PsyCross's libapi.h does not. */
/* u_long as the console's, 32 bits, on every host: the game stores packet
   words and lays out ordering tables through it (`*(u_long *)&p->r0`, `u_long
   ot[16]`), and an LP64 host's unsigned long is 64. PsyCross's headers take
   it only as a pointer, to words it reads as 32-bit (OT_TAG), so its calls
   keep their meaning. A C library may name u_long too (glibc's and Apple's
   <sys/types.h>, which <stdlib.h> may bring): both are included first, and
   the game's u_long is then a name of the port's, under the guard
   Bellissima's and PsyCross's types.h test. */
/* Android's <stdlib.h> brings <stdio.h>, whose sprintf and putchar the
   game declares again by the console's types (sprintf's format not const,
   putchar giving nothing), which a C compiler refuses as a conflict:
   included first with those two renamed, so that the game's are the only
   declarations of them; the calls still reach the C library's. */
#ifdef __ANDROID__
#define sprintf alphaville_libc_sprintf
#define putchar alphaville_libc_putchar
#include <stdio.h>
#undef sprintf
#undef putchar
#endif
#include <sys/types.h>
#include <stdlib.h>
typedef unsigned int alphaville_u_long;
#define u_long alphaville_u_long
#define _ULONG_T

#include "types.h"
#undef TYPES_H

#include <kernel.h>
#include <libetc.h>
#include <libgte.h>
#include <libgpu.h>
#include <libcd.h>
#include <libspu.h>
#include <libpress.h>
#include <inline_c.h>

/* rand and srand as the BIOS's (PsyCross's psx_rand, psx_srand). */
#include <rand.h>

#define PSYQ_INLINE_C_H
#define PSYQ_KERNEL_H
#define PSYQ_LIBCD_H
#define PSYQ_LIBETC_H
#define PSYQ_LIBGPU_H
#define PSYQ_LIBGTE_H
#define PSYQ_LIBPRESS_H
#define PSYQ_LIBSPU_H

/* Bellissima's kernel.h names these two without "struct"; the SDK's, and
   PsyCross's, define the structs only. */
typedef struct EXEC EXEC;
typedef struct DIRENTRY DIRENTRY;

/* The console's memory the game reaches by address (memory.c). */
#include "memory.h"
#define SCRATCHPAD(off) ((char *)alphaville_scratchpad + (off))
#define FIXED_RAM(addr) ALPHAVILLE_FIXED_RAM(addr)
/* A block of the heap whose size is written with sizeof, and its size on
   the console: the build writes the game's calls so (cmake/Game.cmake,
   src/game/console_sizes.txt), and the port's sys_heap_alloc counts it
   (memory.h). */
#define ALPHAVILLE_HEAP_COUNTED(host, console) \
    (alphaville_heap_console_next = (console), sys_heap_alloc(host))

/* The flight's clip masks cull at the wide view's edges (view.c). */
#include "view.h"
#define DISP_CLIP_LEFT alphaville_view_left
#define DISP_CLIP_RIGHT alphaville_view_right
#define DISP_CLIP_TOP alphaville_view_top
#define DISP_CLIP_BOTTOM alphaville_view_bottom
/* The world chosen for the wide view, and its band of clouds (view.c). */
#define MAP_VIEW_X alphaville_map_view_x
#define MAP_VIEW_Y alphaville_map_view_y
#define MAP_VIEW_Z alphaville_map_view_z
#define MAP_VIEW_YAW alphaville_map_view_yaw
#define MAP_VIEW_YAW_HIGH alphaville_map_view_yaw_high
#define SKY_BAND_PRIMS ALPHAVILLE_SKY_BAND_PRIMS
#define SKY_BAND_QUADS alphaville_sky_band_quads
#define SKY_BAND_START alphaville_sky_band_start
#define SKY_BAND_PRIM(j, n) (((j) & 3) + ((n) & ~3))
#define SKY_FOG_DEPTH(d) alphaville_sky_fog_depth(d)
/* The HUD's side elements kept to the wide view's edges (view.c). */
#define HUD_ANCHOR(slot, start, end, side) alphaville_hud_anchor((slot), (start), (end), (side))

/* The hand-written assembly is not built (docs/architecture.md, "Hand-written
   assembly"): INCLUDE_ASM includes nothing, and include_asm.h, which would
   include the assembler's macros, is marked as included. INCLUDE_REGION_ASM
   is INCLUDE_ASM (common.h). */
#define INCLUDE_ASM_H
#define INCLUDE_ASM(FOLDER, NAME)
#define INCLUDE_RODATA(FOLDER, NAME)

/* What only the console's link uses, after every header above, which may
   use both: section and alignment attributes (where the retail linker put
   an object), and __asm__ in its two forms here, a statement that sets an
   assembler symbol (commons.c's ALIAS_AT and others) and a declaration's
   assembler name (`extern int x __asm__("y")`). Without them an alias or a
   second name is an object of its own (stubs.c). */
#define __attribute__(x)
#define __asm__(...)

/* inline as the console's compiler (GNU C89) read it: a function defined
   `inline` in a unit is also an external definition, which other units
   call. C99's inline would leave them none. The host's <math.h>, which
   the port's files of game code include, first: its inline functions
   (macOS's) would otherwise be external definitions in every release's
   units. */
#include <math.h>
#define inline

/* GCC's built-in copy, which the game uses where the console's compiler
   expands it inline; MSVC has no such built-in. */
#ifdef _MSC_VER
#include <string.h>
#define __builtin_memcpy memcpy
#endif

/* The BIOS calls whose names the host has, and the program switch, renamed
   to the port's; the CD calls the port adapts, the frame's end. */
#include "../platform/bios.h"
#include "programs.h"
#include "cd.h"
#include "music.h"
#include "movie.h"
#include "frame.h"

/* The program's names that another program defines too (cmake/Game.cmake). */
#include "game_renames.h"

/* What the port's own versions of game code are written with
   (src/game/replace/). */
#include "replace/replace.h"

#endif /* ALPHAVILLE_PRELUDE_H */

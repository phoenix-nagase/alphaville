/* Forced into every survey unit: PsyCross's SDK headers in place of
   Bellissima's include/psyq/ ones.

   Bellissima's types.h and PsyCross's share the guard TYPES_H, so both are
   taken in here, Bellissima's first. Bellissima's psyq/ headers are then
   marked as already included by their guards: dat00/structs.h and
   dat01/structs.h reach them as "../psyq/...", which no include path can
   redirect. */
#ifndef SURVEY_PRELUDE_H
#define SURVEY_PRELUDE_H

#include "types.h"
#undef TYPES_H

#include <kernel.h>
#include <libetc.h>
#include <libgte.h>
#include <libgpu.h>
#include <libcd.h>
#include <libspu.h>
#include <inline_c.h>

#define PSYQ_INLINE_C_H
#define PSYQ_KERNEL_H
#define PSYQ_LIBCD_H
#define PSYQ_LIBETC_H
#define PSYQ_LIBGPU_H
#define PSYQ_LIBGTE_H
#define PSYQ_LIBSPU_H

/* Bellissima's kernel.h names these two without "struct"; the SDK's, and
   PsyCross's, define the structs only. */
typedef struct EXEC EXEC;
typedef struct DIRENTRY DIRENTRY;

/* rand and srand as the BIOS's (PsyCross's psx_rand, psx_srand). */
#include <rand.h>

/* The hand-written assembly is not built (docs/architecture.md, "Hand-written
   assembly"): INCLUDE_ASM includes nothing, and include_asm.h, which would
   include the assembler's macros, is marked as included. */
#define INCLUDE_ASM_H
#define INCLUDE_ASM(FOLDER, NAME)
#define INCLUDE_RODATA(FOLDER, NAME)

/* The BIOS calls whose names the host has, renamed to Alphaville's. */
#include "../../src/platform/bios.h"

#endif

/* The disc for the game: reading a file at once, which the port's version
   of the game's CD queue uses (replace/cd_queue.inc), and the game's calls
   to the CD library that the port adapts. Included in the game's units
   through prelude.h, after the SDK's headers, so that the calls, and only
   they, become the port's (cd.c).

   - CdReadyCallback and CdSyncCallback: the game's callbacks (the CD
     loader's cdld_ready_cb and cdld_sync_cb) take the interrupt's kind
     alone, where the SDK's CdlCB also takes its result bytes. The console's
     calls do not mind; WebAssembly checks the type of an indirect call
     against the function's and stops the program. The port keeps the
     game's callback and gives PsyCross one of the SDK's type that calls it.
   - CdGetSector: the boot program, and the game program when it goes back
     to the movie player, read a program's image from the disc to the
     address its EXEC record gives, an address in the console's main memory
     (docs/disc.md in Bellissima, "How they run"). The port reads it to its
     copy of that memory (memory.c) instead; the image itself is not run,
     the program is linked in (programs.c). */
#ifndef ALPHAVILLE_CD_H
#define ALPHAVILLE_CD_H

#ifdef __cplusplus
extern "C" {
#endif

/* A callback as the game defines it: the interrupt's kind (CdlComplete,
   CdlDataReady, ...) only. */
typedef void (*AlphavilleCdCallback)(unsigned char intr);

/* As the SDK's: each returns the previous callback. */
CdlCB alphaville_CdReadyCallback(AlphavilleCdCallback func);
CdlCB alphaville_CdSyncCallback(AlphavilleCdCallback func);

/* The SDK's CdGetSector, with an address in the console's main memory
   (0x80000000 to 0x801FFFFF) read as one in memory.c's copy of it. */
int alphaville_CdGetSector(void *madr, int size);

/* Reads `sectors` sectors of 2048 bytes, from the disc position `pos`, to
   `dest`, now: straight from the image, with no drive command, interrupt or
   wait. `dest` may be an address in the console's main memory, as for
   alphaville_CdGetSector. Returns 1, or 0 when the image ends first. */
int alphaville_cd_load(CdlLOC *pos, int sectors, void *dest);

#ifdef __cplusplus
}
#endif

#ifndef ALPHAVILLE_CD_C
#define CdReadyCallback(func) alphaville_CdReadyCallback((AlphavilleCdCallback)(func))
#define CdSyncCallback(func) alphaville_CdSyncCallback((AlphavilleCdCallback)(func))
#define CdGetSector(madr, size) alphaville_CdGetSector(madr, size)
#endif

#endif /* ALPHAVILLE_CD_H */

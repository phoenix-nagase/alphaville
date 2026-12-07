/* The disc for the game: reading a file at once, straight from the image,
   which the port's versions of the game's CD queue and loader use
   (replace/cd_queue.inc, replace/dat00/cd_loader.c). Included in the game's
   units through prelude.h, after the SDK's headers. */
#ifndef ALPHAVILLE_CD_H
#define ALPHAVILLE_CD_H

#ifdef __cplusplus
extern "C" {
#endif

/* Reads `sectors` sectors of 2048 bytes, from the disc position `pos`, to
   `dest`, now: straight from the image, with no drive command, interrupt or
   wait. `dest` is the destination as the game's CD requests keep it, in 32
   bits (alphaville_ptr32, memory.h): an address in the game's memory, or
   one in the console's main memory (0x80000000 to 0x801FFFFF: the boot
   program, and the game program when it goes back to the movie player,
   read a program's image to the address its EXEC record gives; docs/disc.md
   in Bellissima, "How they run"), which is read as one in memory.c's copy
   of it; the image itself is not run, the program is linked in
   (programs.c). Returns 1, or 0 when the image ends first. */
int alphaville_cd_load(CdlLOC *pos, int sectors, unsigned int dest);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_CD_H */

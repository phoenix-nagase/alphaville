/* BIOS calls the game makes that PsyCross cannot give it under their own
   names, because the host has those names already: the C library's open,
   read, write and close, Windows' EnterCriticalSection and
   ExitCriticalSection. PsyCross leaves out the memory card's other file
   calls with them (firstfile, nextfile, erase, format). bios.c has them all
   as bios_*, the memory card's on PsyCross's card images (libmcrd).

   The game's C is compiled with this header included after the SDK's, so a
   call, or a declaration, of open() becomes one of bios_open(). Only the
   function-call form is renamed: a variable or a member called read stays
   as it is. */
#ifndef ALPHAVILLE_BIOS_H
#define ALPHAVILLE_BIOS_H

struct DIRENTRY;

#ifdef __cplusplus
extern "C" {
#endif

/* File calls on the memory cards, "bu00:NAME" (port 1) and "bu10:NAME"
   (port 2). open's mode is the BIOS's: FREAD 1, FWRITE 2, FCREAT 0x200 with
   the number of blocks in the top 16 bits. read and write move multiples of
   128 bytes and return the count, or -1. */
int bios_open(char *name, unsigned int mode);
int bios_close(int fd);
int bios_read(int fd, void *buf, int n);
int bios_write(int fd, void *buf, int n);
struct DIRENTRY *bios_firstfile(char *name, struct DIRENTRY *dir);
struct DIRENTRY *bios_nextfile(struct DIRENTRY *dir);
int bios_erase(char *name);
int bios_format(char *name);

/* Interrupts off and on. Nothing interrupts the game's thread here; the
   state is kept so that the results are the BIOS's: 1 when this call turned
   them off, 0 when they were off already. */
int bios_EnterCriticalSection(void);
void bios_ExitCriticalSection(void);

#ifdef __cplusplus
}
#endif

#ifndef ALPHAVILLE_BIOS_C
#define open(...) bios_open(__VA_ARGS__)
#define close(...) bios_close(__VA_ARGS__)
#define read(...) bios_read(__VA_ARGS__)
#define write(...) bios_write(__VA_ARGS__)
#define firstfile(...) bios_firstfile(__VA_ARGS__)
#define nextfile(...) bios_nextfile(__VA_ARGS__)
#define erase(...) bios_erase(__VA_ARGS__)
#define format(...) bios_format(__VA_ARGS__)
#define EnterCriticalSection(...) bios_EnterCriticalSection(__VA_ARGS__)
#define ExitCriticalSection(...) bios_ExitCriticalSection(__VA_ARGS__)
#endif

#endif /* ALPHAVILLE_BIOS_H */

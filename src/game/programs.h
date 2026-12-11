/* The game's three programs in one executable (docs/architecture.md,
   "Three programs, one executable"): the boot program, the game program
   (dat00) and the movie player (dat01). Where the retail game called the
   BIOS's Exec to start another program, the port switches to that
   program's main.

   Included in the game's units through prelude.h, after the SDK's headers,
   so that the game's calls to Exec, and its declaration of it, become
   alphaville_Exec. */
#ifndef ALPHAVILLE_PROGRAMS_H
#define ALPHAVILLE_PROGRAMS_H

struct EXEC;

#ifdef __cplusplus
extern "C" {
#endif

/* The programs, in the order of their main functions. */
enum
{
    ALPHAVILLE_BOOT,
    ALPHAVILLE_DAT00,
    ALPHAVILLE_DAT01,
    ALPHAVILLE_PROGRAMS
};

/* Runs the boot program, then each program the one before starts, until
   one returns from its main. */
void alphaville_run_programs(void);

/* The program running now: ALPHAVILLE_BOOT, ALPHAVILLE_DAT00 or
   ALPHAVILLE_DAT01. */
int alphaville_program_running(void);

/* The BIOS's Exec: starts the program whose entry point exec->pc0 is.
   Does not return when that is one of the three. */
int alphaville_Exec(struct EXEC *exec, int argc, char **argv);

#ifdef __cplusplus
}
#endif

#ifndef ALPHAVILLE_PROGRAMS_C
#define Exec(...) alphaville_Exec(__VA_ARGS__)
#endif

#endif /* ALPHAVILLE_PROGRAMS_H */

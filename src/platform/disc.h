/* The player's disc (docs/architecture.md, "The disc"): which image to read,
   opening it as the game's CD drive (PsyCross's CD library) and checking
   that it is the game's release, as the game registers it. */
#ifndef ALPHAVILLE_DISC_H
#define ALPHAVILLE_DISC_H

#ifdef __cplusplus
extern "C" {
#endif

/* The game and the release the port plays, as the player is told, and
   how the disc is known: its volume's name and the program SYSTEM.CNF
   names. */
typedef struct
{
    const char *title;   /* "Ace Combat 2" */
    const char *release; /* "USA" */
    const char *volume;  /* "ACECOMBAT2" */
    const char *boot;    /* "SLUS_004.04" */
} AlphavilleDiscInfo;

/* Registers it (copied), before alphaville_disc_open; and what was. */
void alphaville_disc_expect(const AlphavilleDiscInfo *info);
const AlphavilleDiscInfo *alphaville_disc_expected(void);

/* Finds the image and opens it: the one --disc names on the command line
   (remembered for the next runs in alphaville.cfg, in SDL's folder for the
   user's settings), else the one remembered; on the web, the one the player
   chooses in the page. Returns 1 when it is open and is the game's release;
   otherwise says why, to the player and on stderr, and returns 0. */
int alphaville_disc_open(int argc, char **argv);

/* A file of the disc ("\\NAME;1"), read whole into memory the caller
   frees; its size in *size. NULL when it is not there. */
void *alphaville_disc_read_file(const char *name, unsigned int *size);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_DISC_H */

/* The player's disc (docs/architecture.md, "The disc"): which image to read,
   opening it as the game's CD drive (PsyCross's CD library) and checking
   that it is Ace Combat 2 (USA). */
#ifndef ALPHAVILLE_DISC_H
#define ALPHAVILLE_DISC_H

#ifdef __cplusplus
extern "C" {
#endif

/* Finds the image and opens it: the one --disc names on the command line
   (remembered for the next runs in alphaville.cfg, in SDL's folder for the
   user's settings), else the one remembered; on the web, the one the player
   chooses in the page. Returns 1 when it is open and is Ace Combat 2 (USA);
   otherwise says why, to the player and on stderr, and returns 0. */
int alphaville_disc_open(int argc, char **argv);

/* A file of the disc ("\\NAME;1"), read whole into memory the caller
   frees; its size in *size. NULL when it is not there. */
void *alphaville_disc_read_file(const char *name, unsigned int *size);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_DISC_H */

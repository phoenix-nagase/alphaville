/* What the matching build writes into the game's C from the player's disc
   (Bellissima's Makefile, ASSETS), which this repository leaves out
   (assets/): read from the disc at run time instead, into the objects the
   game uses. */
#ifndef ALPHAVILLE_ASSETS_H
#define ALPHAVILLE_ASSETS_H

#ifdef __cplusplus
extern "C" {
#endif

/* The boot program's two title images, from the release's boot program's
   executable on the disc, at the addresses Bellissima's symbol file gives
   (the release's table, release.h): boot_images then points at them. The
   disc must be open (disc.h) and the release chosen. Returns 0, and says
   why, when they cannot be read. */
int alphaville_load_assets(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_ASSETS_H */

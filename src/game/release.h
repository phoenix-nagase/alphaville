/* The releases of Ace Combat 2 in one executable (docs/architecture.md,
   "Every release in one binary"): each release's three programs are
   compiled apart, their names renamed with the release's and the
   program's (cmake/Game.cmake), and the port reaches the one the disc is
   through this table. game_releases.c, written by the build from
   Bellissima's config/, lists the releases the build plays;
   release_part.c, compiled with each program of each release, fills its
   part.

   A function or object of the game's units (Bellissima's, or the port's
   own files of game code, src/game/replace/ and src/game/develop/) that
   the port's other code calls by name is in a part here, and called
   through it (release.c). */
#ifndef ALPHAVILLE_RELEASE_H
#define ALPHAVILLE_RELEASE_H

#include "cheats.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The boot program's: its main, and boot.c's table of its two title
   images, which assets.c points at the images read from the disc. */
typedef struct
{
    void (*main)(void);
    unsigned char **images;
} AlphavilleBootPart;

/* The game program's: its main, the screen it is on (Bellissima's
   sys_mode, view.c), and what the settings menu's Extras and a development
   build's options ask of it (extras.h, develop.c). */
typedef struct
{
    int (*main)(void);
    int *sys_mode;
    const char *(*extras_mission_name)(int mission);
    const char *(*extras_aircraft_name)(int aircraft);
    int (*extras_mission_reached)(int mission);
    int (*extras_aircraft_offered)(int aircraft);
    int (*hud_locked)(void);
    const char *(*save_edit)(AlphavilleSaveEdit *edit, int write);
    int (*develop_steer)(double stick[2], double at[3], int *target);
} AlphavilleDat00Part;

/* The movie player's: its main. */
typedef struct
{
    void (*main)(void);
} AlphavilleDat01Part;

typedef struct
{
    const char *tag;  /* Bellissima's: "usa", "eur", "fra", "ger", "jpn", "jpn1" */
    const char *name; /* the player's: "USA", "Europe", ..., "Japan, Rev 1" */
    const char *boot; /* the boot program's file, which SYSTEM.CNF names: "SLUS_004.04" */
    const char *date; /* the volume's date, YYYYMMDD, where the name is not enough */
    int pal;          /* Europe, France and Germany: 50 frames a second */
    unsigned int starts[3]; /* the programs' entry points, which an EXEC record names */
    unsigned int boot_image0, boot_image1, boot_images_end; /* in the boot program's memory */
    const AlphavilleBootPart *boot_part;
    const AlphavilleDat00Part *dat00_part;
    const AlphavilleDat01Part *dat01_part;
} AlphavilleRelease;

extern const AlphavilleRelease alphaville_releases[];
extern const int alphaville_release_count;

/* The release the disc is (alphaville_release_choose); the first of the
   table until the disc is open. */
extern const AlphavilleRelease *alphaville_release;
void alphaville_release_choose(int index);

/* The display's frames a second on the console for the release: 60, or 50
   for the PAL releases (Europe, France and Germany), whose game runs its
   steps at 25 a second where the others run 30 (Bellissima's NTSC_PAL). */
int alphaville_release_vblanks(void);
int alphaville_release_steps(void);

/* The boot program's file on the disc, as CdSearchFile takes it
   ("\\SLUS_004.04;1"), and the release's product code as the console's
   tools write it ("SLUS-00404"). */
const char *alphaville_release_boot_file(void);
const char *alphaville_release_code(void);

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_RELEASE_H */

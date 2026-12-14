/* What the matching build writes into the game's C from the player's disc,
   read from the disc at run time instead (assets.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "../platform/disc.h"
#include "release.h"
#include "../platform/log.h"

/* boot.c's table of its two title images, which its main shows from
   (the release's, release.h): there it points at the empty boot_image0 and
   boot_image1 (assets/). The boot program's executable holds the images,
   at the addresses the release's table gives. */

/* A PS-X EXE: a 2048-byte header, then the image loaded at t_addr. */
#define EXE_HEADER 0x800
#define EXE_T_ADDR 0x18
#define EXE_T_SIZE 0x1C

static unsigned int exe_word(const unsigned char *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (unsigned int)p[3] << 24;
}

/* The bytes of the boot program's memory from `start` to `end`, from its
   executable `exe` of `size` bytes, in memory of their own. */
static unsigned char *exe_bytes(const unsigned char *exe, unsigned int size,
                                unsigned int start, unsigned int end)
{
    unsigned int t_addr = exe_word(exe + EXE_T_ADDR);
    unsigned int t_size = exe_word(exe + EXE_T_SIZE);
    unsigned char *bytes;

    if (start < t_addr || end < start || end - t_addr > t_size ||
        EXE_HEADER + (end - t_addr) > size)
        return NULL;

    bytes = (unsigned char *)malloc(end - start);
    if (bytes)
        memcpy(bytes, exe + EXE_HEADER + (start - t_addr), end - start);
    return bytes;
}

int alphaville_load_assets(void)
{
    unsigned int size;
    const char *file = alphaville_release_boot_file();
    unsigned char *exe = (unsigned char *)alphaville_disc_read_file(file, &size);
    unsigned char *image0;
    unsigned char *image1;

    if (!exe || size < EXE_HEADER || memcmp(exe, "PS-X EXE", 8) != 0)
    {
        alphaville_error("the disc's %s is not a PlayStation program", file);
        free(exe);
        return 0;
    }

    image0 = exe_bytes(exe, size, alphaville_release->boot_image0, alphaville_release->boot_image1);
    image1 = exe_bytes(exe, size, alphaville_release->boot_image1, alphaville_release->boot_images_end);
    free(exe);

    if (!image0 || !image1)
    {
        alphaville_error("the disc's %s has no title images", file);
        free(image0);
        free(image1);
        return 0;
    }

    /* Kept for as long as the game runs. */
    alphaville_release->boot_part->images[0] = image0;
    alphaville_release->boot_part->images[1] = image1;
    return 1;
}

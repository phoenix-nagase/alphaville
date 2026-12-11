/* What the matching build writes into the game's C from the player's disc,
   read from the disc at run time instead (assets.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "../platform/disc.h"
#include "game_assets.h"
#include "../platform/log.h"

/* boot.c's table of its two title images, which its main shows from: here
   it points at the empty boot_image0 and boot_image1 (assets/). */
extern unsigned char *boot_images[2];

/* The boot program's executable, which holds the images. */
#define BOOT_FILE "\\SLUS_004.04;1"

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
    unsigned char *exe = (unsigned char *)alphaville_disc_read_file(BOOT_FILE, &size);
    unsigned char *image0;
    unsigned char *image1;

    if (!exe || size < EXE_HEADER || memcmp(exe, "PS-X EXE", 8) != 0)
    {
        alphaville_error("the disc's " BOOT_FILE " is not a PlayStation program");
        free(exe);
        return 0;
    }

    image0 = exe_bytes(exe, size, ALPHAVILLE_BOOT_IMAGE0, ALPHAVILLE_BOOT_IMAGE1);
    image1 = exe_bytes(exe, size, ALPHAVILLE_BOOT_IMAGE1, ALPHAVILLE_BOOT_IMAGES_END);
    free(exe);

    if (!image0 || !image1)
    {
        alphaville_error("the disc's " BOOT_FILE " has no title images");
        free(image0);
        free(image1);
        return 0;
    }

    /* Kept for as long as the game runs. */
    boot_images[0] = image0;
    boot_images[1] = image1;
    return 1;
}

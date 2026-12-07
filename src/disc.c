/* The player's disc (disc.h). */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <libcd.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "disc.h"

/* What the disc must be: Ace Combat 2's volume (every release's), and the
   USA release's program, which SYSTEM.CNF names. */
#define DISC_VOLUME "ACECOMBAT2"
#define DISC_BOOT "SLUS_004.04"

#define DISC_SECTOR 2048
#define DISC_PATH_MAX 4096

/* The settings file, in the folder SDL gives for the user's settings. */
#define DISC_CONFIG "alphaville.cfg"

static const char disc_usage[] =
    "Alphaville plays Ace Combat 2 (USA) from your own disc image. Start it "
    "with the image's .cue (beside its .bin), its .bin or its .iso:\n\n"
    "    alphaville --disc <image>\n\n"
    "It is remembered for the next runs.";

/* Tells the player: on stderr, and in a message box where there is a
   desktop. */
static void disc_message(const char *text)
{
    fprintf(stderr, "alphaville: %s\n", text);
#ifndef __EMSCRIPTEN__
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Alphaville", text, NULL);
#endif
}

/* Reads `count` sectors of the disc from sector `lba` into buf. */
static int disc_read_sectors(int lba, int count, void *buf)
{
    CdlLOC loc;

    CdIntToPos(lba, &loc);
    if (!CdControl(CdlSetloc, (u_char *)&loc, NULL))
        return 0;
    if (!CdRead(count, (u_long *)buf, CdlModeSpeed))
        return 0;
    return CdReadSync(0, NULL) == 0;
}

void *alphaville_disc_read_file(const char *name, unsigned int *size)
{
    CdlFILE file;
    unsigned char *buf;
    int sectors;

    if (!CdSearchFile(&file, (char *)name))
        return NULL;

    sectors = (int)((file.size + DISC_SECTOR - 1) / DISC_SECTOR);
    buf = (unsigned char *)malloc((size_t)(sectors ? sectors : 1) * DISC_SECTOR + 1);
    if (!buf)
        return NULL;

    if (!disc_read_sectors(CdPosToInt(&file.pos), sectors, buf))
    {
        free(buf);
        return NULL;
    }

    buf[file.size] = 0; /* text files end there */
    *size = file.size;
    return buf;
}

/* The word after `key` and `=` in a SYSTEM.CNF line, with the device
   ("cdrom:"), the path's backslashes and the version (";1") taken off: the
   program's file name. */
static void disc_boot_name(const char *cnf, char *name, size_t len)
{
    const char *p = strstr(cnf, "BOOT");
    size_t n = 0;

    name[0] = 0;
    if (!p)
        return;
    p = strchr(p, '=');
    if (!p)
        return;
    p++;
    while (*p == ' ' || *p == '\t')
        p++;
    if (strncmp(p, "cdrom:", 6) == 0)
        p += 6;
    while (*p == '\\')
        p++;
    while (*p && *p != ';' && !isspace((unsigned char)*p) && n + 1 < len)
        name[n++] = *p++;
    name[n] = 0;
}

/* Opens the image and checks it is Ace Combat 2 (USA); why not, in why. */
static int disc_check(const char *path, char *why, size_t len)
{
    unsigned char sector[DISC_SECTOR];
    char volume[33];
    char boot[64];
    char *cnf;
    unsigned int size;
    size_t n = strlen(path);
    int i;

    if (n >= 4 && SDL_strcasecmp(path + n - 4, ".chd") == 0)
    {
        snprintf(why, len,
                 "%s is a CHD image, which Alphaville does not read yet. "
                 "chdman (MAME's) turns it back into a .cue and .bin: "
                 "chdman extractcd -i <image>.chd -o <image>.cue",
                 path);
        return 0;
    }

    PsyX_CDFS_Init(path, 0, 0);
    if (!CdInit())
    {
        snprintf(why, len, "%s cannot be read as a disc image (.cue, .bin or .iso).", path);
        return 0;
    }

    /* The primary volume descriptor, sector 16: "CD001", then the volume
       name at 40, 32 characters padded with spaces. */
    if (!disc_read_sectors(16, 1, sector) || sector[0] != 1 ||
        memcmp(sector + 1, "CD001", 5) != 0)
    {
        snprintf(why, len, "%s is not a CD-ROM image: it has no CD-ROM file system.", path);
        return 0;
    }
    memcpy(volume, sector + 40, 32);
    for (i = 32; i > 0 && volume[i - 1] == ' '; i--)
        ;
    volume[i] = 0;
    if (strcmp(volume, DISC_VOLUME) != 0)
    {
        snprintf(why, len, "%s is not Ace Combat 2: its volume is \"%s\", not \"" DISC_VOLUME "\".",
                 path, volume);
        return 0;
    }

    cnf = (char *)alphaville_disc_read_file("\\SYSTEM.CNF;1", &size);
    if (!cnf)
    {
        snprintf(why, len, "%s has no SYSTEM.CNF: it is not a PlayStation disc.", path);
        return 0;
    }
    disc_boot_name(cnf, boot, sizeof(boot));
    free(cnf);
    if (strcmp(boot, DISC_BOOT) != 0)
    {
        snprintf(why, len,
                 "%s is another release of Ace Combat 2 (its program is %s). "
                 "Alphaville plays the USA release, whose program is " DISC_BOOT ".",
                 path, boot[0] ? boot : "not named");
        return 0;
    }

    return 1;
}

#ifdef __EMSCRIPTEN__

/* The web: the player chooses the image's files in the page. They are read
   into the browser's memory and put in Emscripten's file system under
   /disc, without a copy (canOwn); nothing leaves the browser. A .cue is
   chosen with its .bin. `why` is the reason the last choice was refused. */
EM_ASYNC_JS(int, disc_web_choose, (const char *why, char *path, int len), {
    const box = document.createElement("div");
    box.style.cssText = "position:fixed;left:0;right:0;top:0;padding:1em;z-index:1000;" +
        "background:#102030;color:#e0e8f0;font:16px sans-serif";
    const text = document.createElement("p");
    text.textContent = "Alphaville plays Ace Combat 2 (USA) from your own disc image. " +
        "Choose its .cue and .bin together, or its .bin or .iso. " +
        "The image stays in this browser: nothing is uploaded.";
    box.appendChild(text);
    const reason = UTF8ToString(why);
    if (reason) {
        const refused = document.createElement("p");
        refused.style.color = "#ffb0a0";
        refused.textContent = reason;
        box.appendChild(refused);
    }
    const input = document.createElement("input");
    input.type = "file";
    input.multiple = true;
    input.accept = ".cue,.bin,.iso,.img";
    box.appendChild(input);
    document.body.appendChild(box);

    const files = await new Promise(resolve => {
        input.addEventListener("change", () => resolve(Array.from(input.files)));
    });
    text.textContent = "Reading the image...";
    input.remove();

    let cue = "";
    let image = "";
    try { FS.mkdir("/disc"); } catch (e) {}
    for (const file of files) {
        const name = "/disc/" + file.name;
        try { FS.unlink(name); } catch (e) {}
        FS.writeFile(name, new Uint8Array(await file.arrayBuffer()), { canOwn: true });
        if (file.name.toLowerCase().endsWith(".cue"))
            cue = cue || name;
        else
            image = image || name;
    }
    const chosen = cue || image;
    box.remove();
    stringToUTF8(chosen, path, len);
    return chosen ? 1 : 0;
});

int alphaville_disc_open(int argc, char **argv)
{
    static char path[DISC_PATH_MAX];
    char why[DISC_PATH_MAX + 512] = "";

    (void)argc;
    (void)argv;

    /* Until the player chooses Ace Combat 2 (USA). */
    for (;;)
    {
        if (disc_web_choose(why, path, sizeof(path)) && disc_check(path, why, sizeof(why)))
            return 1;
        fprintf(stderr, "alphaville: %s\n", why[0] ? why : "no image chosen");
    }
}

#else

/* alphaville.cfg in the folder SDL gives for the user's settings; NULL if
   there is none. */
static char *disc_config_path(void)
{
    char *dir = SDL_GetPrefPath("", "Alphaville");
    char *path;

    if (!dir)
        return NULL;
    path = (char *)malloc(strlen(dir) + sizeof(DISC_CONFIG));
    if (path)
    {
        strcpy(path, dir);
        strcat(path, DISC_CONFIG);
    }
    SDL_free(dir);
    return path;
}

/* The disc remembered in the settings ("disc=PATH"), into path. */
static int disc_remembered(char *path, size_t len)
{
    char *config = disc_config_path();
    char line[DISC_PATH_MAX + 16];
    FILE *f;
    int found = 0;

    if (!config)
        return 0;
    f = fopen(config, "r");
    free(config);
    if (!f)
        return 0;

    while (!found && fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = 0;
        if (strncmp(line, "disc=", 5) == 0 && line[5] && strlen(line + 5) < len)
        {
            strcpy(path, line + 5);
            found = 1;
        }
    }
    fclose(f);
    return found;
}

/* Remembers the disc in the settings, by its full path. */
static void disc_remember(const char *path)
{
    char *config = disc_config_path();
    char full[DISC_PATH_MAX];
    FILE *f;

#ifdef _WIN32
    if (!_fullpath(full, path, sizeof(full)))
#else
    if (strlen(path) >= sizeof(full) || !realpath(path, full))
#endif
        return;

    if (!config)
        return;
    f = fopen(config, "w");
    free(config);
    if (!f)
        return;
    fprintf(f, "disc=%s\n", full);
    fclose(f);
}

int alphaville_disc_open(int argc, char **argv)
{
    static char path[DISC_PATH_MAX];
    char why[DISC_PATH_MAX + 512];
    int given = 0;
    int i;

    for (i = 1; i < argc - 1; i++)
    {
        if (strcmp(argv[i], "--disc") == 0 && strlen(argv[i + 1]) < sizeof(path))
        {
            strcpy(path, argv[i + 1]);
            given = 1;
        }
    }

    if (!given && !disc_remembered(path, sizeof(path)))
    {
        disc_message(disc_usage);
        return 0;
    }

    if (!disc_check(path, why, sizeof(why)))
    {
        if (!given)
        {
            /* The remembered one has moved, or changed. */
            size_t n = strlen(why);
            snprintf(why + n, sizeof(why) - n, "\n\n%s", disc_usage);
        }
        disc_message(why);
        return 0;
    }

    if (given)
        disc_remember(path);
    return 1;
}

#endif

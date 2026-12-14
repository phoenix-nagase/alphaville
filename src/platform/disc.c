/* The player's disc (disc.h). */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <libcd.h>
#include <libgte.h>
#include <libgpu.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PsyX/PsyX_public.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "disc.h"
#include "prefs.h"
#include "settings.h"
#include "log.h"
#ifdef __ANDROID__
#include "android.h"
#endif

/* What the disc may be (alphaville_disc_expect): the game's volume, and a
   release's program, which SYSTEM.CNF names, and the volume's date where
   the program is not enough; which of them it is. */
static AlphavilleDiscInfo disc_infos[ALPHAVILLE_DISC_RELEASES] = { { "the game", "", "", "", "" } };
static int disc_count = 1;
static int disc_release = -1;
#define disc_info disc_infos[0]

#define DISC_SECTOR 2048
#define DISC_PATH_MAX 4096


void alphaville_disc_expect(const AlphavilleDiscInfo *infos, int count)
{
    int i;

    if (count > ALPHAVILLE_DISC_RELEASES)
        count = ALPHAVILLE_DISC_RELEASES;
    for (i = 0; i < count; i++)
        disc_infos[i] = infos[i];
    disc_count = count > 0 ? count : 1;
}

int alphaville_disc_release(void)
{
    return disc_release;
}

/* The releases, for the player: "USA (SLUS_004.04), Europe (...)". */
static void disc_releases(char *text, size_t len)
{
    size_t n = 0;
    int i;

    text[0] = 0;
    for (i = 0; i < disc_count && n < len; i++)
    {
        int written = snprintf(text + n, len - n, "%s%s (%s)", i ? ", " : "", disc_infos[i].release,
                               disc_infos[i].boot);
        if (written < 0)
            break;
        n += (size_t)written;
    }
}

const AlphavilleDiscInfo *alphaville_disc_expected(void)
{
    return &disc_info;
}

/* How to start it, for the player. */
static void disc_usage(char *text, size_t len)
{
    char releases[1024];

    disc_releases(releases, sizeof releases);
    snprintf(text, len,
             "Alphaville plays %s from your own disc image, of any of its releases: %s. "
             "Start it with the image's .cue (beside its .bin), its .bin, .iso or .chd:\n\n"
             "    alphaville --disc <image>\n\n"
             "or drop the image on the program. It is remembered for the next runs.",
             disc_info.title, releases);
}

/* Tells the player: on stderr, and in a message box where there is a
   desktop, but not on the game's own time (--fast, the tests), where
   nobody is there to close it. */
static void disc_message(const char *text)
{
    alphaville_error("%s", text);
#if defined(__ANDROID__)
    /* Android: the activity's first screen says it, and asks for another
       image (android.c). */
    alphaville_android_refused(text);
#elif !defined(__EMSCRIPTEN__)
    if (!PsyX_IsVirtualTime())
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

/* Opens the image and checks it is one of the game's releases, which it
   keeps in disc_release; why not, in why. */
static int disc_check(const char *path, char *why, size_t len)
{
    unsigned char sector[DISC_SECTOR];
    char volume[33];
    char date[9];
    char boot[64];
    char releases[1024];
    char *cnf;
    unsigned int size;
    int i;

    disc_release = -1;

    PsyX_CDFS_Init(path, 0, 0);
    if (!CdInit())
    {
        snprintf(why, len, "%s cannot be read as a disc image (.cue, .bin, .iso or .chd).", path);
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
    /* The volume's creation date at 813, "YYYYMMDDHHMMSScc" and its zone. */
    memcpy(date, sector + 813, 8);
    date[8] = 0;
    if (strcmp(volume, disc_info.volume) != 0)
    {
        snprintf(why, len, "%s is not %s: its volume is \"%s\", not \"%s\".", path, disc_info.title, volume,
                 disc_info.volume);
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
    for (i = 0; i < disc_count; i++)
    {
        if (strcmp(boot, disc_infos[i].boot) == 0 && strcmp(volume, disc_infos[i].volume) == 0 &&
            (!disc_infos[i].date[0] || strcmp(date, disc_infos[i].date) == 0))
        {
            disc_release = i;
            alphaville_log("the disc is %s (%s), %s, its volume of %.4s-%.2s-%.2s",
                           disc_infos[i].title, disc_infos[i].release, boot, date, date + 4, date + 6);
            return 1;
        }
    }

    disc_releases(releases, sizeof releases);
    snprintf(why, len,
             "%s is a release of %s that Alphaville does not play (its program is %s, its volume of "
             "%.4s-%.2s-%.2s). It plays these: %s.",
             path, disc_info.title, boot[0] ? boot : "not named", date, date + 4, date + 6, releases);
    return 0;
}

#ifdef __EMSCRIPTEN__

/* The web: the player chooses the image's files in the page. They are read
   into the browser's memory and put in Emscripten's file system under
   /disc, without a copy (canOwn); nothing leaves the browser. A .cue is
   chosen with its .bin. `why` is the reason the last choice was refused. */
EM_ASYNC_JS(int, disc_web_choose, (const char *game, const char *why, char *path, int len), {
    const box = document.createElement("div");
    box.style.cssText = "position:fixed;left:0;right:0;top:0;padding:1em;z-index:1000;" +
        "background:#102030;color:#e0e8f0;font:16px sans-serif";
    const text = document.createElement("p");
    text.textContent = "Alphaville plays " + UTF8ToString(game) + " from your own disc image. " +
        "Choose its .cue and .bin together, or its .bin, .iso or .chd. " +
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
    input.accept = ".cue,.bin,.iso,.img,.chd";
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
    char game[256];

    (void)argc;
    (void)argv;

    /* Until the player chooses one of the game's releases. */
    snprintf(game, sizeof game, "%s", disc_info.title);
    for (;;)
    {
        if (disc_web_choose(game, why, path, sizeof(path)) && disc_check(path, why, sizeof(why)))
            return 1;
        alphaville_error("%s", why[0] ? why : "no image chosen");
    }
}

#else

/* The disc remembered in the settings ("disc=PATH"), into path. */
static int disc_remembered(char *path, size_t len)
{
    const char *disc = alphaville_setting("disc");

    if (!disc || !disc[0] || strlen(disc) >= len)
        return 0;
    strcpy(path, disc);
    return 1;
}

/* Remembers the disc in the settings, by its full path. */
static void disc_remember(const char *path)
{
    char full[DISC_PATH_MAX];

#ifdef _WIN32
    if (!_fullpath(full, path, sizeof(full)))
#else
    if (strlen(path) >= sizeof(full) || !realpath(path, full))
#endif
        return;
    alphaville_setting_set("disc", full);
}

int alphaville_disc_open(int argc, char **argv)
{
    static char path[DISC_PATH_MAX];
    char why[DISC_PATH_MAX + 1024];
    char usage[1024];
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

    /* A single argument that is not an option: an image dropped on the
       program (Windows' Explorer starts it so). */
    if (argc == 2 && argv[1][0] != '-' && strlen(argv[1]) < sizeof(path))
    {
        strcpy(path, argv[1]);
        given = 1;
    }

    disc_usage(usage, sizeof usage);
    if (!given && !disc_remembered(path, sizeof(path)))
    {
        disc_message(usage);
        return 0;
    }

    if (!disc_check(path, why, sizeof(why)))
    {
        if (!given)
        {
            /* The remembered one has moved, or changed. */
            size_t n = strlen(why);
            snprintf(why + n, sizeof(why) - n, "\n\n%s", usage);
        }
        disc_message(why);
        return 0;
    }

    if (given)
        disc_remember(path);
    return 1;
}

#endif

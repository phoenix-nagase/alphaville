/* The BIOS calls of bios.h. The memory card's file calls work on PsyCross's
   card images (libmcrd: 0.MCD and 1.MCD, one per port), whose calls finish
   at once; the BIOS's are the same calls with a file descriptor. The game
   starts the cards first (InitCARD, StartCARD), and learns how a read, a
   write or a format went from the card events, which these deliver as the
   BIOS does when the card answers. */
#define ALPHAVILLE_BIOS_C

/* PsyCross's headers first: its types.h defines NBBY as the C library's
   do, which then redefine it without a warning (theirs are system headers). */
#include <kernel.h>
#include <libapi.h>
#include <libmcrd.h>

#include <string.h>

#include "bios.h"

#define BIOS_FREAD 0x0001
#define BIOS_FWRITE 0x0002
#define BIOS_FCREAT 0x0200

#define BIOS_FILES 16
#define BIOS_NAME_LEN 20 /* a card file's name, as in its directory frame */
#define BIOS_DIR_MAX 15  /* files on a card: one block each at least */

typedef struct
{
    int used;
    int chan;
    int mode;
    int pos;
    char name[BIOS_NAME_LEN + 1];
} BiosFile;

static BiosFile bios_files[BIOS_FILES];

/* firstfile's matches, which nextfile hands out in turn */
static struct DIRENTRY bios_dir[BIOS_DIR_MAX];
static int bios_dir_count;
static int bios_dir_next;

static int bios_critical;

/* "buP0:NAME" (port P) to libmcrd's channel (P << 4) and the name after
   the colon; -1 for another device, or a multitap's slots (buP1: to buP3:),
   which have no card here */
static int bios_card_path(const char *path, const char **file)
{
    if (strncmp(path, "bu", 2) != 0 || (path[2] != '0' && path[2] != '1') ||
        path[3] != '0' || path[4] != ':')
        return -1;

    *file = path + 5;
    return (path[2] - '0') << 4;
}

/* the result left by a libmcrd call that has finished */
static int bios_card_result(int started)
{
    int cmds, result;

    if (!started || MemCardSync(0, &cmds, &result) != 1)
        return McErrCardNotExist;

    return result;
}

int bios_open(char *name, unsigned int mode)
{
    const char *file;
    int chan = bios_card_path(name, &file);
    int fd;

    if (chan < 0 || strlen(file) > BIOS_NAME_LEN)
        return -1;

    for (fd = 0; fd < BIOS_FILES && bios_files[fd].used; fd++)
        ;

    if (fd == BIOS_FILES)
        return -1;

    if (mode & BIOS_FCREAT)
    {
        int blocks = mode >> 16;

        if (MemCardCreateFile(chan, (char *)file, blocks ? blocks : 1) != McErrNone)
            return -1;
    }
    else
    {
        if (MemCardOpen(chan, (char *)file, 0) != McErrNone)
            return -1;

        MemCardClose();
    }

    bios_files[fd].used = 1;
    bios_files[fd].chan = chan;
    bios_files[fd].mode = mode;
    bios_files[fd].pos = 0;
    strcpy(bios_files[fd].name, file);

    return fd;
}

int bios_close(int fd)
{
    if (fd < 0 || fd >= BIOS_FILES || !bios_files[fd].used)
        return -1;

    bios_files[fd].used = 0;
    return fd;
}

static int bios_transfer(int fd, void *buf, int n, int write)
{
    BiosFile *f;
    int started;

    if (fd < 0 || fd >= BIOS_FILES || !bios_files[fd].used || n < 0)
        return -1;

    f = &bios_files[fd];

    if (!(f->mode & (write ? BIOS_FWRITE : BIOS_FREAD)))
        return -1;

    if (write)
        started = MemCardWriteFile(f->chan, f->name, (unsigned int *)buf, f->pos, n);
    else
        started = MemCardReadFile(f->chan, f->name, (unsigned int *)buf, f->pos, n);

    if (bios_card_result(started) != McErrNone)
    {
        DeliverEvent(SwCARD, EvSpERROR);
        return -1;
    }

    DeliverEvent(SwCARD, EvSpIOE);

    f->pos += n;
    return n;
}

int bios_read(int fd, void *buf, int n)
{
    return bios_transfer(fd, buf, n, 0);
}

int bios_write(int fd, void *buf, int n)
{
    return bios_transfer(fd, buf, n, 1);
}

struct DIRENTRY *bios_firstfile(char *name, struct DIRENTRY *dir)
{
    const char *pattern;
    int chan = bios_card_path(name, &pattern);

    bios_dir_count = 0;
    bios_dir_next = 0;

    if (chan < 0)
        return NULL;

    if (MemCardGetDirentry(chan, (char *)(*pattern ? pattern : "*"), bios_dir,
                           &bios_dir_count, 0, BIOS_DIR_MAX) != McErrNone)
        bios_dir_count = 0;

    return bios_nextfile(dir);
}

struct DIRENTRY *bios_nextfile(struct DIRENTRY *dir)
{
    if (bios_dir_next >= bios_dir_count)
        return NULL;

    *dir = bios_dir[bios_dir_next++];
    return dir;
}

int bios_erase(char *name)
{
    const char *file;
    int chan = bios_card_path(name, &file);

    if (chan < 0)
        return 0;

    return MemCardDeleteFile(chan, (char *)file) == McErrNone;
}

int bios_format(char *name)
{
    const char *file;
    int chan = bios_card_path(name, &file);

    if (chan < 0)
        return 0;

    if (MemCardFormat(chan) != McErrNone)
    {
        DeliverEvent(HwCARD, EvSpERROR);
        return 0;
    }

    DeliverEvent(HwCARD, EvSpIOE);
    return 1;
}

int bios_EnterCriticalSection(void)
{
    int was_on = !bios_critical;

    bios_critical = 1;
    return was_on;
}

void bios_ExitCriticalSection(void)
{
    bios_critical = 0;
}

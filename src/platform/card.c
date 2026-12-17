/* Saves as files (card.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#endif

#include "card.h"
#include "prefs.h"
#include "log.h"

/* A file being written, until it replaces the card's file. */
#define CARD_NEW ".new"

/* The card's folder, "card1" or "card2" in the player's folder, made if it
   is not there; NULL when there is no card. */
static char *card_folder(int port, int slot)
{
    char name[8];
    char *path;

    if (port < 0 || port > 1 || slot != 0)
        return NULL;

    sprintf(name, "card%d", port + 1);
    path = alphaville_prefs_path(name);
    if (path && !alphaville_prefs_mkdir(path))
    {
        free(path);
        path = NULL;
    }
    return path;
}

/* A card file's name as the game gives it: 1 to 20 characters, none that a
   folder would take for a path. */
static int card_name_ok(const char *name)
{
    size_t n = strlen(name);

    return n > 0 && n <= ALPHAVILLE_CARD_NAME && name[0] != '.' &&
           strpbrk(name, "/\\:") == NULL;
}

/* The file `name` (and `suffix`) on the card; NULL when there is no card or
   the name cannot be a card's. */
static char *card_file(int port, int slot, const char *name, const char *suffix)
{
    char *folder;
    char *path;

    if (!card_name_ok(name))
        return NULL;
    folder = card_folder(port, slot);
    if (!folder)
        return NULL;

    path = (char *)malloc(strlen(folder) + strlen(name) + strlen(suffix) + 2);
    if (path)
        sprintf(path, "%s/%s%s", folder, name, suffix);
    free(folder);
    return path;
}

int alphaville_card_check(int port, int slot)
{
    char *folder = card_folder(port, slot);

    free(folder);
    return folder != NULL;
}

/* Adds a file of the folder to the list, if it can be a card's. */
static int card_list(AlphavilleCardFile *files, int count, int max, const char *name, long size)
{
    size_t n = strlen(name);

    if (count >= max || !card_name_ok(name) ||
        (n >= sizeof(CARD_NEW) - 1 && strcmp(name + n - (sizeof(CARD_NEW) - 1), CARD_NEW) == 0))
        return count;

    strcpy(files[count].name, name);
    files[count].size = (int)((size + ALPHAVILLE_CARD_BLOCK - 1) / ALPHAVILLE_CARD_BLOCK) *
                        ALPHAVILLE_CARD_BLOCK;
    return count + 1;
}

int alphaville_card_dir(int port, int slot, AlphavilleCardFile *files, int max)
{
    char *folder = card_folder(port, slot);
    int count = 0;

    if (!folder)
        return 0;

#ifdef _WIN32
    {
        WIN32_FIND_DATAA found;
        HANDLE find;
        char *pattern = (char *)malloc(strlen(folder) + 3);

        if (pattern)
        {
            sprintf(pattern, "%s\\*", folder);
            find = FindFirstFileA(pattern, &found);
            if (find != INVALID_HANDLE_VALUE)
            {
                do
                {
                    if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                        count = card_list(files, count, max, found.cFileName,
                                          (long)found.nFileSizeLow);
                } while (FindNextFileA(find, &found));
                FindClose(find);
            }
            free(pattern);
        }
    }
#else
    {
        DIR *dir = opendir(folder);
        struct dirent *entry;
        struct stat st;

        if (dir)
        {
            while ((entry = readdir(dir)) != NULL)
            {
                char *path = (char *)malloc(strlen(folder) + strlen(entry->d_name) + 2);

                if (!path)
                    break;
                sprintf(path, "%s/%s", folder, entry->d_name);
                if (stat(path, &st) == 0 && S_ISREG(st.st_mode))
                    count = card_list(files, count, max, entry->d_name, (long)st.st_size);
                free(path);
            }
            closedir(dir);
        }
    }
#endif

    free(folder);
    return count;
}

int alphaville_card_read(int port, int slot, const char *name, void *buf, int size)
{
    char *path = card_file(port, slot, name, "");
    FILE *f;
    int ok = 0;

    if (!path || size < 0)
    {
        free(path);
        return -1;
    }

    f = fopen(path, "rb");
    if (f)
    {
        ok = fread(buf, 1, (size_t)size, f) == (size_t)size;
        fclose(f);
    }
    if (!ok)
        alphaville_error("cannot read the save %s", path);
    free(path);
    return ok ? 0 : -1;
}

int alphaville_card_block(const char *name, void *block)
{
    char *path = card_file(0, 0, name, "");
    FILE *f = path ? fopen(path, "rb") : NULL;
    int ok = 0;

    free(path);
    if (f)
    {
        ok = fread(block, 1, ALPHAVILLE_CARD_BLOCK, f) == ALPHAVILLE_CARD_BLOCK &&
             fgetc(f) == EOF && !ferror(f);
        fclose(f);
    }
    return ok;
}

static int card_write(char *path, char *temp, const void *buf, int size, int create)
{
    struct stat st;
    FILE *f;
    int ok = 0;

    if (path && temp && size >= 0 && (create || stat(path, &st) == 0))
    {
        f = fopen(temp, "wb");
        if (f)
        {
            ok = fwrite(buf, 1, (size_t)size, f) == (size_t)size;
            ok = fclose(f) == 0 && ok;
        }
#ifdef _WIN32
        ok = ok && MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING);
#else
        ok = ok && rename(temp, path) == 0;
#endif
        if (!ok)
        {
            remove(temp);
            alphaville_error("cannot write the save %s", path);
        }
        else
        {
            alphaville_prefs_sync();
        }
    }

    free(path);
    free(temp);
    return ok ? 0 : -1;
}

int alphaville_card_write(int port, int slot, const char *name, const void *buf,
                          int size, int create)
{
    return card_write(card_file(port, slot, name, ""), card_file(port, slot, name, CARD_NEW),
                      buf, size, create);
}

int alphaville_card_backup(const char *name, const void *block)
{
    return strlen(name) == ALPHAVILLE_CARD_NAME &&
           card_write(card_file(0, 0, name, ".bak"), card_file(0, 0, name, ".bak" CARD_NEW),
                      block, ALPHAVILLE_CARD_BLOCK, 1) == 0;
}

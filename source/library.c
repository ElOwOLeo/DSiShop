#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include <nds.h>

#include "library.h"
#include "net.h"
#include "sfx.h"
#include "nds_loader_arm9.h"
#include "storage.h"

#define LAST_PATH STORE_DIR "/last_played.txt"

LibraryEntry library[MAX_LIBRARY];
int libraryCount;

static int compare(const void *left, const void *right)
{
    const LibraryEntry *a = left, *b = right;
    if (a->lastPlayed != b->lastPlayed)
        return b->lastPlayed - a->lastPlayed;
    return strcasecmp(a->title, b->title);
}

void libraryScan(void)
{
    char last[192] = "", path[160];
    FILE *file = fopen(LAST_PATH, "r");
    if (file)
    {
        if (fgets(last, sizeof(last), file))
            last[strcspn(last, "\r\n")] = '\0';
        fclose(file);
    }
    libraryCount = 0;
    DIR *directory = opendir(ROMS_DIR);
    if (!directory)
        return;
    struct dirent *entry;
    while (libraryCount < MAX_LIBRARY && (entry = readdir(directory)))
    {
        size_t length = strlen(entry->d_name);
        if (length < 5 || length >= sizeof(library[0].file) || entry->d_name[0] == '.' || strcasecmp(entry->d_name + length - 4, ".nds"))
            continue;
        LibraryEntry *item = &library[libraryCount++];
        snprintf(item->file, sizeof(item->file), "%.63s", entry->d_name);
        snprintf(item->title, sizeof(item->title), "%.*s", (int)length - 4, entry->d_name);
        for (int i = 0; i < gameCount; i++)
            if (!strcasecmp(games[i].file, item->file))
                snprintf(item->title, sizeof(item->title), "%s", games[i].name);
        snprintf(path, sizeof(path), ROMS_DIR "/%s", item->file);
        item->lastPlayed = !strcmp(path, last);
        struct stat info;
        item->size = stat(path, &info) == 0 ? info.st_size : 0;
    }
    closedir(directory);
    qsort(library, libraryCount, sizeof(library[0]), compare);
}

bool libraryLaunch(const char *path)
{
    struct stat info;
    if (stat(path, &info) != 0)
        return false;
    if (!strncmp(path, ROMS_DIR "/", strlen(ROMS_DIR) + 1))
    {
        FILE *file = fopen(LAST_PATH, "w");
        if (file)
        {
            fputs(path, file);
            fclose(file);
        }
    }
    netShutdown();
    sfxShutdown();
    setBrightness(3, 0);
    irqSet(IRQ_VBLANK, NULL);
    const char *arguments[] = { path };
    runNdsFile(path, 1, arguments);
    return false;
}

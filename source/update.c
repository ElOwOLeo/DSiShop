#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#include "sync.h"
#include "update.h"

#define MARGIN (2 * 1024 * 1024)
#define VERSION_PATH CACHE_DIR "/version.json"

__attribute__((used)) static const char marker[] = APP_MARKER;

static bool hasMarker(const char *path)
{
    static char block[4096 + sizeof(marker)];
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    size_t kept = 0, got, length = sizeof(marker) - 1;
    bool found = false;
    while (!found && (got = fread(block + kept, 1, 4096, file)) > 0)
    {
        size_t total = kept + got;
        for (size_t i = 0; i + length <= total && !found; i++)
            found = block[i] == marker[0] && !memcmp(block + i, marker, length);
        kept = total < length - 1 ? total : length - 1;
        memmove(block, block + total - kept, kept);
    }
    fclose(file);
    return found;
}

bool updateValidImage(const char *path)
{
    return hasMarker(path);
}

const char *updateTarget(const char *self)
{
    if (hasMarker(BOOT_PATH))
        return BOOT_PATH;
    if (self && !strncmp(self, "sd:/", 4) && strcasecmp(self, BOOT_PATH) && hasMarker(self))
        return self;
    return NULL;
}

NetError updateCheck(UpdateInfo *info, NetTick tick)
{
    char relative[64];
    NetError error = netStart(tick);
    if (error != NET_OK)
        return error;
    snprintf(relative, sizeof(relative), "update/version.json?t=%lu", (unsigned long)time(NULL));
    error = syncFetch(relative, VERSION_PATH, 4096, NULL, tick);
    if (error != NET_OK)
        return error;
    return storageReadUpdate(VERSION_PATH, info) ? NET_OK : NET_CORRUPT;
}

static bool copyFile(const char *source, const char *destination)
{
    static char block[16384];
    FILE *input = fopen(source, "rb");
    FILE *output = input ? fopen(destination, "wb") : NULL;
    bool ok = output != NULL;
    size_t got;
    while (ok && (got = fread(block, 1, sizeof(block), input)) > 0)
        ok = fwrite(block, 1, got, output) == got;
    if (ok && ferror(input))
        ok = false;
    if (output && fclose(output) != 0)
        ok = false;
    if (input)
        fclose(input);
    return ok;
}

NetError updateInstall(const UpdateInfo *info, const char *target, NetTick tick)
{
    char part[256];
    snprintf(part, sizeof(part), "%s.part", target);
    uint32_t existing = syncFileSize(part);
    if (existing > info->size)
        existing = 0;
    if (storageFreeBytes() < 2ULL * info->size - existing + MARGIN)
        return NET_SPACE;
    NetError error = syncResume(info->url, part, info->size, NULL, info->sha256, tick);
    if (error != NET_OK)
        return error;
    if (!hasMarker(part))
        error = NET_CORRUPT;
    else if (!strcasecmp(target, BOOT_PATH) && !copyFile(BOOT_PATH, BACKUP_PATH))
        error = NET_WRITE;
    else
    {
        remove(target);
        if (rename(part, target) != 0)
        {
            if (!strcasecmp(target, BOOT_PATH))
                copyFile(BACKUP_PATH, BOOT_PATH);
            error = NET_WRITE;
        }
    }
    remove(part);
    return error;
}

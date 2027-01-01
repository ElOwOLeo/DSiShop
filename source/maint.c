#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <mbedtls/sha256.h>
#include <nds.h>

#include "config.h"
#include "lan.h"
#include "maint.h"
#include "sources.h"
#include "storage.h"
#include "sync.h"
#include "update.h"

#define MINIMUM_APP_SIZE 65536

static uint8_t block[16384];

bool fileExists(const char *path)
{
    return access(path, F_OK) == 0;
}

bool fileSwap(const char *source, const char *destination)
{
    char old[264];
    snprintf(old, sizeof(old), "%s.old", destination);
    remove(old);
    bool existed = rename(destination, old) == 0;
    if (rename(source, destination) != 0)
    {
        if (existed)
            rename(old, destination);
        return false;
    }
    remove(old);
    return true;
}

bool fileCopy(const char *source, const char *destination)
{
    char temporary[264];
    snprintf(temporary, sizeof(temporary), "%s.tmp", destination);
    FILE *input = fopen(source, "rb");
    FILE *output = input ? fopen(temporary, "wb") : NULL;
    bool ok = output != NULL;
    size_t got;
    while (ok && (got = fread(block, 1, sizeof(block), input)) > 0)
        ok = fwrite(block, 1, got, output) == got;
    if (input && ferror(input))
        ok = false;
    if (output && fclose(output) != 0)
        ok = false;
    if (input)
        fclose(input);
    ok = ok && syncFileSize(temporary) == syncFileSize(source) && fileSwap(temporary, destination);
    if (!ok)
        remove(temporary);
    return ok;
}

void savesFind(const char *file, SavePaths *paths)
{
    int stem = (int)strlen(file) - 4;
    snprintf(paths->save, sizeof(paths->save), ROMS_DIR "/saves/%.*s.sav", stem, file);
    snprintf(paths->backup, sizeof(paths->backup), "%s.bak", paths->save);
    if (!fileExists(paths->save) && !fileExists(paths->backup))
    {
        snprintf(paths->save, sizeof(paths->save), ROMS_DIR "/%.*s.sav", stem, file);
        snprintf(paths->backup, sizeof(paths->backup), "%s.bak", paths->save);
    }
    paths->hasSave = fileExists(paths->save);
    paths->hasBackup = fileExists(paths->backup);
}

bool savesBackup(const SavePaths *paths)
{
    return fileCopy(paths->save, paths->backup);
}

bool savesRestore(const SavePaths *paths)
{
    return fileCopy(paths->backup, paths->save);
}

NetError verifyRom(const char *file, uint32_t size, const char *sha256, NetTick tick)
{
    char path[160], text[65];
    unsigned char hash[32];
    snprintf(path, sizeof(path), ROMS_DIR "/%s", file);
    if (syncFileSize(path) != size)
        return NET_CORRUPT;
    FILE *input = fopen(path, "rb");
    if (!input)
        return NET_WRITE;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    NetError error = NET_OK;
    size_t got;
    transferred = 0;
    while (error == NET_OK && (got = fread(block, 1, sizeof(block), input)) > 0)
    {
        mbedtls_sha256_update(&sha, block, got);
        transferred += got;
        if (!tick())
            error = NET_CANCELLED;
    }
    if (error == NET_OK && (ferror(input) || transferred != size))
        error = NET_WRITE;
    fclose(input);
    mbedtls_sha256_finish(&sha, hash);
    mbedtls_sha256_free(&sha);
    for (int i = 0; i < 32; i++)
        snprintf(text + i * 2, 3, "%02x", hash[i]);
    return error == NET_OK && strcmp(text, sha256) ? NET_CORRUPT : error;
}

bool rollbackAvailable(void)
{
    return syncFileSize(BACKUP_PATH) >= MINIMUM_APP_SIZE;
}

bool rollbackApply(void)
{
    return rollbackAvailable() && updateValidImage(BACKUP_PATH) && fileCopy(BACKUP_PATH, BOOT_PATH);
}

static void measure(const char *folder, uint64_t *games, uint64_t *saves)
{
    DIR *directory = opendir(folder);
    if (!directory)
        return;
    struct dirent *entry;
    while ((entry = readdir(directory)))
    {
        char path[512];
        struct stat info;
        snprintf(path, sizeof(path), "%s/%s", folder, entry->d_name);
        if (stat(path, &info) != 0 || S_ISDIR(info.st_mode))
            continue;
        *(strstr(entry->d_name, ".sav") ? saves : games) += info.st_size;
    }
    closedir(directory);
}

static void measureImages(const char *folder, void *context)
{
    measure(folder, context, context);
}

void usageMeasure(Usage *usage)
{
    *usage = (Usage){ 0, 0, 0 };
    measure(ROMS_DIR, &usage->games, &usage->saves);
    measure(ROMS_DIR "/saves", &usage->games, &usage->saves);
    sourcesEachImageFolder(measureImages, &usage->cache);
}

void systemMeasure(SystemInfo *info)
{
    unsigned battery = pmGetBatteryState();
    usageMeasure(&info->usage);
    info->freeBytes = storageFreeBytes();
    info->batteryLevel = PM_BATT_LEVEL(battery);
    info->charging = battery & PM_BATT_CHARGING;
    info->online = netOnline();
    info->address[0] = '\0';
    if (info->online)
        lanAddress(info->address, sizeof(info->address));
    info->hasBackup = rollbackAvailable();
}

#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "net.h"

typedef struct {
    char save[192];
    char backup[200];
    bool hasSave;
    bool hasBackup;
} SavePaths;

typedef struct {
    uint64_t games;
    uint64_t saves;
    uint64_t cache;
} Usage;

typedef struct {
    Usage usage;
    uint64_t freeBytes;
    char address[16];
    int batteryLevel;
    bool charging;
    bool online;
    bool hasBackup;
} SystemInfo;

void systemMeasure(SystemInfo *info);
bool fileExists(const char *path);
bool fileCopy(const char *source, const char *destination);
bool fileSwap(const char *source, const char *destination);
void savesFind(const char *file, SavePaths *paths);
bool savesBackup(const SavePaths *paths);
bool savesRestore(const SavePaths *paths);
NetError verifyRom(const char *file, uint32_t size, const char *sha256, NetTick tick);
bool rollbackAvailable(void);
bool rollbackApply(void);
void usageMeasure(Usage *usage);

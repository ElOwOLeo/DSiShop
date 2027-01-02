#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "config.h"
#include "i18n.h"

#define MAX_SHOTS 3

typedef enum { GAME_NOT_INSTALLED, GAME_INSTALLED, GAME_UPDATE } GameState;

typedef struct {
    char id[48];
    char name[64];
    char author[48];
    char version[16];
    char localVersion[16];
    char file[64];
    char description[256];
    char crc32[9];
    char sha256[65];
    char ndsPath[200];
    char iconPath[80];
    char coverPath[80];
    char iconHash[12];
    char coverHash[12];
    char tags[96];
    char players[9];
    char addedDate[11];
    char changelog[168];
    char shotPath[MAX_SHOTS][80];
    char shotHash[MAX_SHOTS][12];
    int shotCount;
    int versionCode;
    int localVersionCode;
    uint32_t size;
    GameState state;
} Game;

typedef struct {
    Language language;
    int sound;
    int music;
    bool carousel;
    int celebrated;
    bool dark;
    int accent;
    int storeSort;
    int shelfFilter;
    int shelfSort;
    int themeMode;
    bool mute;
    int saverDelay;
    int saverStyle;
} Settings;

typedef struct {
    int build;
    uint32_t size;
    char url[200];
    char sha256[65];
    char notes[96];
} UpdateInfo;

extern Game games[MAX_GAMES];
extern int gameCount;
extern Settings settings;

bool storageInit(void);
bool storageLoadCatalog(void);
void storageLoadSettings(void);
bool storageSaveSettings(void);
bool storageDeleteGame(const Game *game);
void storageClearCache(void);
bool storageLoadImage(const char *kind, const char *id, uint16_t *pixels, int count);
uint64_t storageFreeBytes(void);
bool storageReadUpdate(const char *path, UpdateInfo *info);
bool storageCatalogValid(const char *path);
bool storageRecordInstall(const Game *game);

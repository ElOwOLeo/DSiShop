#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include <fat.h>

#include "activity.h"
#include "sources.h"
#include "storage.h"
#include "vendor/cJSON.h"

#define INSTALLED_PATH STORE_DIR "/installed.json"
#define CONFIG_PATH STORE_DIR "/config.json"
#define MAX_JSON_BYTES (256 * 1024)

Game games[MAX_GAMES];
int gameCount;
Settings settings = { .language = LANG_AUTO, .sound = 3, .music = 2 };

static const char *const languageNames[LANG_COUNT] = { "auto", "es", "en" };

static cJSON *readJson(const char *path)
{
    activityPulse();
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    cJSON *json = NULL;
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    if (size > 0 && size <= MAX_JSON_BYTES)
    {
        char *text = malloc(size + 1);
        if (text && fread(text, 1, size, file) == (size_t)size)
        {
            text[size] = '\0';
            json = cJSON_Parse(text);
        }
        free(text);
    }
    fclose(file);
    return json;
}

static bool writeJson(const char *path, const cJSON *json)
{
    activityPulse();
    char temporary[128];
    snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    char *text = cJSON_PrintUnformatted(json);
    FILE *file = text ? fopen(temporary, "wb") : NULL;
    bool ok = file && fputs(text, file) >= 0;
    if (file && fclose(file) != 0)
        ok = false;
    free(text);
    if (ok)
    {
        remove(path);
        ok = rename(temporary, path) == 0;
    }
    return ok;
}

static const char *stringOf(const cJSON *object, const char *key)
{
    const char *value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(object, key));
    return value ? value : "";
}

static int numberOf(const cJSON *object, const char *key)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, key);
    return cJSON_IsNumber(item) ? item->valueint : 0;
}

static bool isSafeName(const char *name)
{
    return name[0] && name[0] != '.' && !strpbrk(name, "/\\:");
}

static bool isSafeRom(const char *name)
{
    size_t length = strlen(name);
    return isSafeName(name) && length > 4 && length < 64 && !strcasecmp(name + length - 4, ".nds");
}

bool storageInit(void)
{
    if (!fatInitDefault() || access("sd:/", F_OK) != 0)
        return false;
    mkdir(ROMS_DIR, 0777);
    mkdir(STORE_DIR, 0777);
    mkdir(CACHE_DIR, 0777);
    mkdir(CACHE_DIR "/icons", 0777);
    mkdir(CACHE_DIR "/covers", 0777);
    mkdir(CACHE_DIR "/shots", 0777);
    mkdir(STORE_DIR "/certs", 0777);
    return true;
}

static void applyInstalled(Game *game, const cJSON *installed)
{
    const cJSON *entry;
    cJSON_ArrayForEach(entry, cJSON_GetObjectItemCaseSensitive(installed, "games"))
    {
        if (strcmp(stringOf(entry, "id"), game->id))
            continue;
        char path[160];
        snprintf(path, sizeof(path), ROMS_DIR "/%s", game->file);
        if (access(path, F_OK) != 0)
            return;
        game->localVersionCode = numberOf(entry, "version_code");
        snprintf(game->localVersion, sizeof(game->localVersion), "%s", stringOf(entry, "version"));
        game->state = game->versionCode > game->localVersionCode ? GAME_UPDATE : GAME_INSTALLED;
        return;
    }
}

bool storageLoadCatalog(void)
{
    gameCount = 0;
    char path[192];
    sourcesCachePath(path, sizeof(path), "catalog.json");
    cJSON *catalog = readJson(path);
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(catalog, "games");
    bool ok = cJSON_IsArray(list) && numberOf(catalog, "schema_version") == 1;
    cJSON *installed = readJson(INSTALLED_PATH);
    const cJSON *entry;
    list = ok ? list : NULL;
    cJSON_ArrayForEach(entry, list)
    {
        const char *id = stringOf(entry, "id");
        const char *file = stringOf(entry, "file");
        if (gameCount == MAX_GAMES || !isSafeName(id) || strlen(id) >= 48 || !isSafeRom(file))
            continue;
        Game *game = &games[gameCount++];
        memset(game, 0, sizeof(*game));
        snprintf(game->id, sizeof(game->id), "%s", id);
        snprintf(game->file, sizeof(game->file), "%s", file);
        snprintf(game->name, sizeof(game->name), "%s", stringOf(entry, "name"));
        snprintf(game->author, sizeof(game->author), "%s", stringOf(entry, "author"));
        snprintf(game->version, sizeof(game->version), "%s", stringOf(entry, "version"));
        snprintf(game->description, sizeof(game->description), "%s", stringOf(entry, "description"));
        const struct { char *out; size_t size; const char *key; } fields[] = {
            { game->crc32, sizeof(game->crc32), "crc32" }, { game->sha256, sizeof(game->sha256), "sha256" }, { game->ndsPath, sizeof(game->ndsPath), "nds_path" },
            { game->iconPath, sizeof(game->iconPath), "icon_path" }, { game->coverPath, sizeof(game->coverPath), "cover_path" },
            { game->iconHash, sizeof(game->iconHash), "icon_hash" }, { game->coverHash, sizeof(game->coverHash), "cover_hash" } };
        for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++)
            snprintf(fields[i].out, fields[i].size, "%s", stringOf(entry, fields[i].key));
        game->versionCode = numberOf(entry, "version_code");
        game->size = numberOf(entry, "size_bytes");
        snprintf(game->tags, sizeof(game->tags), "%s", stringOf(entry, "tags"));
        snprintf(game->players, sizeof(game->players), "%s", stringOf(entry, "players"));
        snprintf(game->addedDate, sizeof(game->addedDate), "%s", stringOf(entry, "added_date"));
        snprintf(game->changelog, sizeof(game->changelog), "%s", stringOf(entry, "changelog"));
        const cJSON *shot;
        cJSON_ArrayForEach(shot, cJSON_GetObjectItemCaseSensitive(entry, "screenshots"))
        {
            const char *hash = stringOf(shot, "hash");
            if (game->shotCount == MAX_SHOTS || !isSafeName(hash) || strlen(hash) >= sizeof(game->shotHash[0]))
                continue;
            snprintf(game->shotPath[game->shotCount], sizeof(game->shotPath[0]), "%s", stringOf(shot, "path"));
            snprintf(game->shotHash[game->shotCount], sizeof(game->shotHash[0]), "%s", hash);
            game->shotCount++;
        }
        applyInstalled(game, installed);
    }
    cJSON_Delete(installed);
    cJSON_Delete(catalog);
    return ok;
}

void storageLoadSettings(void)
{
    cJSON *json = readJson(CONFIG_PATH);
    for (int i = 0; i < LANG_COUNT; i++)
        if (!strcmp(stringOf(json, "language"), languageNames[i]))
            settings.language = i;
    const cJSON *sound = cJSON_GetObjectItemCaseSensitive(json, "sound");
    settings.sound = cJSON_IsNumber(sound) ? sound->valueint : cJSON_IsFalse(sound) ? 0 : 3;
    const cJSON *music = cJSON_GetObjectItemCaseSensitive(json, "music");
    settings.music = cJSON_IsNumber(music) ? music->valueint & 3 : cJSON_IsFalse(music) ? 0 : 2;
    settings.carousel = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(json, "carousel"));
    settings.celebrated = numberOf(json, "celebrated");
    settings.accent = (unsigned)numberOf(json, "accent") % 5;
    settings.dark = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(json, "dark"));
    settings.themeMode = cJSON_GetObjectItemCaseSensitive(json, "theme") ? (unsigned)numberOf(json, "theme") % 6 : settings.dark;
    settings.mute = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(json, "mute"));
    settings.saverDelay = (unsigned)numberOf(json, "saver_delay") % 4;
    settings.saverStyle = (unsigned)numberOf(json, "saver_style") % 3;
    settings.storeSort = (unsigned)numberOf(json, "store_sort") % 4;
    settings.shelfFilter = (unsigned)numberOf(json, "shelf_filter") % 4;
    settings.shelfSort = (unsigned)numberOf(json, "shelf_sort") % 3;
    cJSON_Delete(json);
}

bool storageSaveSettings(void)
{
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "language", languageNames[settings.language]);
    cJSON_AddNumberToObject(json, "sound", settings.sound);
    cJSON_AddNumberToObject(json, "music", settings.music);
    cJSON_AddBoolToObject(json, "carousel", settings.carousel);
    cJSON_AddNumberToObject(json, "accent", settings.accent);
    cJSON_AddNumberToObject(json, "celebrated", settings.celebrated);
    cJSON_AddBoolToObject(json, "dark", settings.dark);
    cJSON_AddNumberToObject(json, "theme", settings.themeMode);
    cJSON_AddBoolToObject(json, "mute", settings.mute);
    cJSON_AddNumberToObject(json, "saver_delay", settings.saverDelay);
    cJSON_AddNumberToObject(json, "saver_style", settings.saverStyle);
    cJSON_AddNumberToObject(json, "store_sort", settings.storeSort);
    cJSON_AddNumberToObject(json, "shelf_filter", settings.shelfFilter);
    cJSON_AddNumberToObject(json, "shelf_sort", settings.shelfSort);
    bool ok = writeJson(CONFIG_PATH, json);
    cJSON_Delete(json);
    return ok;
}

bool storageDeleteGame(const Game *game)
{
    char path[160];
    snprintf(path, sizeof(path), ROMS_DIR "/%s", game->file);
    if (remove(path) != 0)
        return false;
    cJSON *installed = readJson(INSTALLED_PATH);
    cJSON *list = cJSON_GetObjectItemCaseSensitive(installed, "games");
    for (int i = cJSON_GetArraySize(list) - 1; i >= 0; i--)
        if (!strcmp(stringOf(cJSON_GetArrayItem(list, i), "id"), game->id))
            cJSON_DeleteItemFromArray(list, i);
    bool ok = !installed || writeJson(INSTALLED_PATH, installed);
    cJSON_Delete(installed);
    return ok;
}

static void clearDirectory(const char *path, void *context)
{
    DIR *directory = opendir(path);
    if (!directory)
        return;
    struct dirent *entry;
    while ((entry = readdir(directory)))
    {
        char child[320];
        snprintf(child, sizeof(child), "%s/%s", path, entry->d_name);
        if (entry->d_name[0] != '.')
            remove(child);
    }
    closedir(directory);
}

void storageClearCache(void)
{
    sourcesEachImageFolder(clearDirectory, NULL);
}

bool storageLoadImage(const char *kind, const char *id, uint16_t *pixels, int count)
{
    activityPulse();
    char path[192], name[96];
    snprintf(name, sizeof(name), "%s/%s.bin", kind, id);
    sourcesCachePath(path, sizeof(path), name);
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    bool ok = fread(pixels, 2, count, file) == (size_t)count;
    fclose(file);
    return ok;
}

uint64_t storageFreeBytes(void)
{
    struct statvfs info;
    if (statvfs("sd:/", &info) != 0)
        return 0;
    return (uint64_t)info.f_bavail * info.f_frsize;
}

bool storageCatalogValid(const char *path)
{
    cJSON *catalog = readJson(path);
    bool ok = numberOf(catalog, "schema_version") == 1 && cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(catalog, "games"));
    cJSON_Delete(catalog);
    return ok;
}

bool storageRecordInstall(const Game *game)
{
    cJSON *installed = readJson(INSTALLED_PATH);
    if (!installed)
        installed = cJSON_CreateObject();
    cJSON *list = cJSON_GetObjectItemCaseSensitive(installed, "games");
    if (!list)
        list = cJSON_AddArrayToObject(installed, "games");
    for (int i = cJSON_GetArraySize(list) - 1; i >= 0; i--)
        if (!strcmp(stringOf(cJSON_GetArrayItem(list, i), "id"), game->id))
            cJSON_DeleteItemFromArray(list, i);
    cJSON *entry = cJSON_CreateObject();
    cJSON_AddStringToObject(entry, "id", game->id);
    cJSON_AddNumberToObject(entry, "version_code", game->versionCode);
    cJSON_AddStringToObject(entry, "version", game->version);
    cJSON_AddStringToObject(entry, "file", game->file);
    cJSON_AddStringToObject(entry, "crc32", game->crc32);
    cJSON_AddItemToArray(list, entry);
    bool ok = writeJson(INSTALLED_PATH, installed);
    cJSON_Delete(installed);
    return ok;
}

bool storageReadUpdate(const char *path, UpdateInfo *info)
{
    cJSON *json = readJson(path);
    info->build = numberOf(json, "build");
    info->size = numberOf(json, "size");
    snprintf(info->notes, sizeof(info->notes), "%s", stringOf(json, "notes"));
    snprintf(info->url, sizeof(info->url), "%s", stringOf(json, "url"));
    snprintf(info->sha256, sizeof(info->sha256), "%s", stringOf(json, "sha256"));
    cJSON_Delete(json);
    return info->build > 0 && info->size > 0 && info->url[0] && strlen(info->sha256) == 64;
}

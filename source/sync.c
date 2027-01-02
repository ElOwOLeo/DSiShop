#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <mbedtls/sha256.h>

#include "sources.h"
#include "sync.h"
#include "activity.h"

#define MARGIN (2 * 1024 * 1024)
#define MAX_RETRIES 3
#define RETRY_FRAMES 120

typedef struct {
    const char *path;
    FILE *file;
    uint32_t crc;
    uint32_t length;
    uint32_t limit;
    bool overflow;
    mbedtls_sha256_context sha;
} Output;

static char digest[65];
static char fileBuffer[32768];

volatile uint32_t transferred;

static uint32_t crcTable[256];

static void buildCrcTable(void)
{
    for (uint32_t i = 0; i < 256; i++)
    {
        uint32_t value = i;
        for (int bit = 0; bit < 8; bit++)
            value = value & 1 ? 0xEDB88320 ^ (value >> 1) : value >> 1;
        crcTable[i] = value;
    }
}

static void resetOutput(Output *output)
{
    output->crc = 0xFFFFFFFF;
    output->length = 0;
    output->overflow = false;
    transferred = 0;
    mbedtls_sha256_free(&output->sha);
    mbedtls_sha256_init(&output->sha);
    mbedtls_sha256_starts(&output->sha, 0);
}

static void absorb(Output *output, const void *data, size_t length)
{
    const uint8_t *bytes = data;
    for (size_t i = 0; i < length; i++)
        output->crc = crcTable[(output->crc ^ bytes[i]) & 0xFF] ^ (output->crc >> 8);
    mbedtls_sha256_update(&output->sha, data, length);
    output->length += length;
    transferred = output->length;
}

static bool writeSink(const void *data, size_t length, void *context)
{
    activityPulse();
    Output *output = context;
    if (length > output->limit - output->length)
    {
        output->overflow = true;
        return false;
    }
    if (fwrite(data, 1, length, output->file) != length)
        return false;
    absorb(output, data, length);
    return true;
}

static bool openOutput(Output *output, const char *mode)
{
    output->file = fopen(output->path, mode);
    if (!output->file)
        return false;
    setvbuf(output->file, fileBuffer, _IOFBF, sizeof(fileBuffer));
    return true;
}

static bool restartIfFull(int status, void *context)
{
    Output *output = context;
    if (status != 200 || !output->length)
        return true;
    fclose(output->file);
    resetOutput(output);
    return openOutput(output, "wb");
}

static void finishDigest(Output *output)
{
    unsigned char hash[32];
    mbedtls_sha256_context copy;
    mbedtls_sha256_init(&copy);
    mbedtls_sha256_clone(&copy, &output->sha);
    mbedtls_sha256_finish(&copy, hash);
    mbedtls_sha256_free(&copy);
    for (int i = 0; i < 32; i++)
        snprintf(digest + i * 2, 3, "%02x", hash[i]);
}

static void buildUrl(char *url, size_t size, const char *relative)
{
    snprintf(url, size, "%s%s", strncmp(relative, "https://", 8) ? STORE_BASE_URL : "", relative);
}

const char *syncDigest(void)
{
    return digest;
}

uint32_t syncFileSize(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 ? (uint32_t)info.st_size : 0;
}

NetError syncFetch(const char *relative, const char *path, uint32_t limit, uint32_t *crc, NetTick tick)
{
    char url[384];
    buildCrcTable();
    buildUrl(url, sizeof(url), relative);
    Output output = { .path = path, .limit = limit };
    mbedtls_sha256_init(&output.sha);
    resetOutput(&output);
    NetError error = NET_WRITE;
    if (openOutput(&output, "wb"))
    {
        error = netGet(url, writeSink, &output, tick);
        finishDigest(&output);
        if (fclose(output.file) != 0 && error == NET_OK)
            error = NET_WRITE;
        if (error != NET_OK)
            remove(path);
    }
    mbedtls_sha256_free(&output.sha);
    if (crc)
        *crc = ~output.crc;
    return error;
}

static NetError loadPart(Output *output, NetTick tick)
{
    static uint8_t block[16384];
    resetOutput(output);
    FILE *file = fopen(output->path, "rb");
    if (!file)
        return NET_OK;
    NetError error = NET_OK;
    size_t got;
    while (error == NET_OK && (got = fread(block, 1, sizeof(block), file)) > 0)
    {
        absorb(output, block, got);
        if (tick && !tick())
            error = NET_CANCELLED;
    }
    if (error == NET_OK && ferror(file))
        error = NET_WRITE;
    fclose(file);
    return error;
}

static void discardPart(Output *output)
{
    remove(output->path);
    resetOutput(output);
}

static bool verified(Output *output, const char *crc, const char *sha256)
{
    char text[9];
    finishDigest(output);
    snprintf(text, sizeof(text), "%08lx", (unsigned long)(uint32_t)~output->crc);
    return output->length == output->limit && (!crc || !strcmp(text, crc)) && (!sha256 || !strcmp(digest, sha256));
}

static bool isTransient(NetError error)
{
    if (error == NET_HTTP)
        return netStatus() >= 500 || netStatus() == 429;
    return error == NET_NO_WIFI || error == NET_DNS || error == NET_CONNECT || error == NET_TLS || error == NET_TIMEOUT;
}

static NetError transferPart(Output *output, const char *url, const char *crc, const char *sha256, NetTick tick)
{
    int retries = 0;
    bool resumed = false, restarted = false, complete = false;
    while (1)
    {
        if (syncFileSize(output->path) > output->limit)
            discardPart(output);
        if (syncFileSize(output->path) != output->length)
        {
            NetError error = loadPart(output, tick);
            if (error != NET_OK)
                return error;
            resumed = true;
        }
        if (complete || output->length == output->limit)
        {
            if (verified(output, crc, sha256))
                return NET_OK;
            discardPart(output);
            if (!resumed || restarted)
                return NET_CORRUPT;
            restarted = true;
            resumed = complete = false;
        }
        NetError error = netStart(tick);
        if (error == NET_OK)
        {
            if (output->length)
                resumed = true;
            if (!openOutput(output, output->length ? "ab" : "wb"))
                return NET_WRITE;
            error = netGetFrom(url, output->length, writeSink, restartIfFull, output, tick);
            if (output->file && fclose(output->file) != 0 && error == NET_OK)
                error = NET_WRITE;
        }
        if (error == NET_OK || output->overflow)
        {
            complete = true;
            continue;
        }
        bool rejected = error == NET_HTTP && (netStatus() == 416 || netStatus() == 206);
        if ((!rejected && !isTransient(error)) || retries == MAX_RETRIES)
            return error;
        retries++;
        if (rejected)
            discardPart(output);
        else if (!netWait(RETRY_FRAMES, tick))
            return NET_CANCELLED;
    }
}

NetError syncResume(const char *relative, const char *part, uint32_t size, const char *crc, const char *sha256, NetTick tick)
{
    char url[384];
    buildCrcTable();
    buildUrl(url, sizeof(url), relative);
    Output output = { .path = part, .limit = size };
    mbedtls_sha256_init(&output.sha);
    resetOutput(&output);
    NetError error = transferPart(&output, url, crc, sha256, tick);
    mbedtls_sha256_free(&output.sha);
    return error;
}

static const char *sourceUrl(const char *relative)
{
    static char url[384];
    snprintf(url, sizeof(url), "%s%s", strncmp(relative, "https://", 8) ? sourcesBaseUrl() : "", relative);
    return url;
}

NetError syncProbe(const char *baseUrl, NetTick tick)
{
    char url[384];
    NetError error = netStart(tick);
    if (error != NET_OK)
        return error;
    snprintf(url, sizeof(url), "%scatalog.json", baseUrl);
    error = syncFetch(url, CACHE_DIR "/probe.json", 256 * 1024, NULL, tick);
    if (error == NET_OK && !storageCatalogValid(CACHE_DIR "/probe.json"))
        error = NET_CORRUPT;
    remove(CACHE_DIR "/probe.json");
    return error;
}

static bool replace(const char *source, const char *destination)
{
    char backup[192];
    snprintf(backup, sizeof(backup), "%s.bak", destination);
    remove(backup);
    bool existed = rename(destination, backup) == 0;
    if (rename(source, destination) != 0)
    {
        if (existed)
            rename(backup, destination);
        return false;
    }
    remove(backup);
    return true;
}

static NetError syncImage(const char *kind, const char *id, const char *relative, const char *hash, uint32_t size, NetTick tick)
{
    char path[192], hashPath[192], temporary[200], known[16] = "", name[96];
    snprintf(name, sizeof(name), "%s/%s.bin", kind, id);
    sourcesCachePath(path, sizeof(path), name);
    snprintf(name, sizeof(name), "%s/%s.hash", kind, id);
    sourcesCachePath(hashPath, sizeof(hashPath), name);
    snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    FILE *file = fopen(hashPath, "r");
    if (file)
    {
        fgets(known, sizeof(known), file);
        fclose(file);
    }
    if (!strcmp(known, hash) && access(path, F_OK) == 0)
        return NET_OK;
    NetError error = syncFetch(sourceUrl(relative), temporary, size, NULL, tick);
    if (error != NET_OK)
        return error;
    if (transferred != size || !replace(temporary, path))
    {
        remove(temporary);
        return NET_CORRUPT;
    }
    file = fopen(hashPath, "w");
    if (file)
    {
        fputs(hash, file);
        fclose(file);
    }
    return NET_OK;
}

NetError syncShot(const Game *game, int index, NetTick tick)
{
    char key[64];
    NetError error = netStart(tick);
    if (error != NET_OK)
        return error;
    snprintf(key, sizeof(key), "%s-%s", game->id, game->shotHash[index]);
    return syncImage("shots", key, game->shotPath[index], game->shotHash[index], 24576, tick);
}

NetError syncStore(NetTick tick)
{
    NetError error = netStart(tick);
    if (error != NET_OK)
        return error;
    char fresh[192], catalog[192];
    sourcesCachePath(fresh, sizeof(fresh), "catalog.new");
    sourcesCachePath(catalog, sizeof(catalog), "catalog.json");
    error = syncFetch(sourceUrl("catalog.json"), fresh, 256 * 1024, NULL, tick);
    if (error != NET_OK)
        return error;
    if (!storageCatalogValid(fresh) || !replace(fresh, catalog))
        return NET_CORRUPT;
    storageLoadCatalog();
    for (int i = 0; i < gameCount; i++)
    {
        Game *game = &games[i];
        error = syncImage("icons", game->id, game->iconPath, game->iconHash, 2048, tick);
        if (error == NET_OK || error == NET_HTTP || error == NET_CORRUPT)
            error = syncImage("covers", game->id, game->coverPath, game->coverHash, 24576, tick);
        if (error != NET_OK && error != NET_HTTP && error != NET_CORRUPT)
            return error;
    }
    return NET_OK;
}

NetError syncDownload(const Game *game, NetTick tick)
{
    char path[160], part[168];
    snprintf(path, sizeof(path), ROMS_DIR "/%s", game->file);
    snprintf(part, sizeof(part), "%s.part", path);
    uint32_t existing = syncFileSize(part);
    transferred = 0;
    if (existing > game->size)
        existing = 0;
    if (storageFreeBytes() < (uint64_t)game->size - existing + MARGIN)
        return NET_SPACE;
    NetError error = syncResume(sourceUrl(game->ndsPath), part, game->size, game->crc32, game->sha256[0] ? game->sha256 : NULL, tick);
    if (error != NET_OK)
        return error;
    return replace(part, path) && storageRecordInstall(game) ? NET_OK : NET_WRITE;
}

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <mbedtls/sha256.h>

#include "sync.h"

#define MARGIN (2 * 1024 * 1024)

typedef struct {
    FILE *file;
    uint32_t crc;
    uint32_t limit;
    mbedtls_sha256_context sha;
} Output;

static char digest[65];

volatile uint32_t transferred;

static uint32_t crcTable[256];

static bool writeSink(const void *data, size_t length, void *context)
{
    Output *output = context;
    if (transferred + length > output->limit)
        return false;
    const uint8_t *bytes = data;
    for (size_t i = 0; i < length; i++)
        output->crc = crcTable[(output->crc ^ bytes[i]) & 0xFF] ^ (output->crc >> 8);
    transferred += length;
    mbedtls_sha256_update(&output->sha, data, length);
    return fwrite(data, 1, length, output->file) == length;
}

const char *syncDigest(void)
{
    return digest;
}

NetError syncFetch(const char *relative, const char *path, uint32_t limit, uint32_t *crc, NetTick tick)
{
    static char buffer[32768];
    for (uint32_t i = 0; i < 256; i++)
    {
        uint32_t value = i;
        for (int bit = 0; bit < 8; bit++)
            value = value & 1 ? 0xEDB88320 ^ (value >> 1) : value >> 1;
        crcTable[i] = value;
    }
    char url[384];
    snprintf(url, sizeof(url), "%s%s", strncmp(relative, "https://", 8) ? STORE_BASE_URL : "", relative);
    Output output = { fopen(path, "wb"), 0xFFFFFFFF, limit };
    if (!output.file)
        return NET_WRITE;
    mbedtls_sha256_init(&output.sha);
    mbedtls_sha256_starts(&output.sha, 0);
    setvbuf(output.file, buffer, _IOFBF, sizeof(buffer));
    transferred = 0;
    NetError error = netGet(url, writeSink, &output, tick);
    unsigned char hash[32];
    mbedtls_sha256_finish(&output.sha, hash);
    mbedtls_sha256_free(&output.sha);
    for (int i = 0; i < 32; i++)
        snprintf(digest + i * 2, 3, "%02x", hash[i]);
    if (fclose(output.file) != 0 && error == NET_OK)
        error = NET_WRITE;
    if (error != NET_OK)
        remove(path);
    if (crc)
        *crc = ~output.crc;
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
    char path[160], hashPath[160], temporary[168], known[16] = "";
    snprintf(path, sizeof(path), CACHE_DIR "/%s/%s.bin", kind, id);
    snprintf(hashPath, sizeof(hashPath), CACHE_DIR "/%s/%s.hash", kind, id);
    snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    FILE *file = fopen(hashPath, "r");
    if (file)
    {
        fgets(known, sizeof(known), file);
        fclose(file);
    }
    if (!strcmp(known, hash) && access(path, F_OK) == 0)
        return NET_OK;
    NetError error = syncFetch(relative, temporary, size, NULL, tick);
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

NetError syncStore(NetTick tick)
{
    NetError error = netStart(tick);
    if (error != NET_OK)
        return error;
    error = syncFetch("catalog.json", CACHE_DIR "/catalog.new", 256 * 1024, NULL, tick);
    if (error != NET_OK)
        return error;
    if (!storageCatalogValid(CACHE_DIR "/catalog.new") || !replace(CACHE_DIR "/catalog.new", CACHE_DIR "/catalog.json"))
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
    transferred = 0;
    if (storageFreeBytes() < (uint64_t)game->size + MARGIN)
        return NET_SPACE;
    NetError error = netStart(tick);
    if (error != NET_OK)
        return error;
    uint32_t crc;
    error = syncFetch(game->ndsPath, part, game->size, &crc, tick);
    if (error != NET_OK)
        return error;
    char text[9];
    snprintf(text, sizeof(text), "%08lx", (unsigned long)crc);
    if (transferred != game->size || strcmp(text, game->crc32) || (game->sha256[0] && strcmp(digest, game->sha256)))
        error = NET_CORRUPT;
    else if (!replace(part, path) || !storageRecordInstall(game))
        error = NET_WRITE;
    remove(part);
    return error;
}

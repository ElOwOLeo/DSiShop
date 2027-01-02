#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>

#include <nds.h>
#include <dswifi9.h>
#include <mbedtls/sha256.h>

#include "config.h"
#include "lan.h"
#include "activity.h"
#include "maint.h"
#include "profile.h"
#include "storage.h"
#include "sync.h"

#define HEADER_SIZE 44
#define IDLE_FRAMES (60 * 15)
#define ROM_LIMIT (256u * 1024 * 1024)
#define SAVE_LIMIT (16u * 1024 * 1024)
#define MARGIN (2 * 1024 * 1024)

typedef enum { REPLY_OK, REPLY_HEADER, REPLY_NAME, REPLY_SIZE, REPLY_SPACE, REPLY_WRITE, REPLY_HASH } Reply;

static uint8_t buffer[16384];

void lanAddress(char *out, size_t length)
{
    uint32_t address = Wifi_GetIP();
    snprintf(out, length, "%u.%u.%u.%u", (unsigned)(address & 255), (unsigned)(address >> 8 & 255),
        (unsigned)(address >> 16 & 255), (unsigned)(address >> 24));
}

uint8_t *lanBuffer(size_t *size)
{
    *size = sizeof(buffer);
    return buffer;
}

NetError lanWriteExact(int client, const uint8_t *data, size_t length, NetTick tick)
{
    unsigned since = frameCount;
    while (length)
    {
        int sent = send(client, data, length, 0);
        if (sent > 0)
        {
            data += sent;
            length -= sent;
            since = frameCount;
        }
        else if (sent < 0 && errno != EWOULDBLOCK && errno != EAGAIN)
            return NET_CONNECT;
        else if (frameCount - since > IDLE_FRAMES)
            return NET_TIMEOUT;
        else
            swiWaitForVBlank();
        if (!tick())
            return NET_CANCELLED;
    }
    return NET_OK;
}

NetError lanReadExact(int client, uint8_t *out, size_t length, NetTick tick)
{
    unsigned since = frameCount;
    while (length)
    {
        int got = recv(client, out, length, 0);
        if (got > 0)
        {
            out += got;
            length -= got;
            since = frameCount;
        }
        else if (got == 0 || (errno != EWOULDBLOCK && errno != EAGAIN))
            return NET_CONNECT;
        else if (frameCount - since > IDLE_FRAMES)
            return NET_TIMEOUT;
        else
            swiWaitForVBlank();
        if (!tick())
            return NET_CANCELLED;
    }
    return NET_OK;
}

static void reply(int client, Reply code)
{
    uint8_t value = code;
    send(client, &value, 1, 0);
}

static bool safeName(const char *name)
{
    size_t length = strlen(name);
    if (length < 5 || length >= 64 || name[0] == '.' || strstr(name, "..") || strpbrk(name, "/\\:*?\"<>|"))
        return false;
    for (size_t i = 0; i < length; i++)
        if (name[i] < 32 || name[i] > 126)
            return false;
    return !strcasecmp(name + length - 4, ".nds") || !strcasecmp(name + length - 4, ".sav");
}

static void destination(LanFile *file)
{
    char nested[192], plain[192];
    snprintf(plain, sizeof(plain), ROMS_DIR "/%s", file->name);
    snprintf(nested, sizeof(nested), ROMS_DIR "/saves/%s", file->name);
    bool inside = !file->isRom && (fileExists(nested) || (!fileExists(plain) && fileExists(ROMS_DIR "/saves")));
    snprintf(file->path, sizeof(file->path), "%s", inside ? nested : plain);
}

static NetError receiveBody(int client, LanFile *file, const char *part, uint32_t size, const uint8_t *expected, NetTick tick)
{
    activityPulse();
    FILE *output = fopen(part, "wb");
    if (!output)
    {
        reply(client, REPLY_WRITE);
        return NET_WRITE;
    }
    reply(client, REPLY_OK);
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    NetError error = NET_OK;
    Reply result = REPLY_OK;
    file->started = frameCount;
    while (error == NET_OK && transferred < size)
    {
        size_t length = size - transferred < sizeof(buffer) ? size - transferred : sizeof(buffer);
        error = lanReadExact(client, buffer, length, tick);
        if (error != NET_OK)
            break;
        if (fwrite(buffer, 1, length, output) != length)
        {
            error = NET_WRITE;
            result = REPLY_WRITE;
        }
        mbedtls_sha256_update(&sha, buffer, length);
        transferred += length;
    }
    unsigned char hash[32];
    mbedtls_sha256_finish(&sha, hash);
    mbedtls_sha256_free(&sha);
    if (fclose(output) != 0 && error == NET_OK)
    {
        error = NET_WRITE;
        result = REPLY_WRITE;
    }
    if (error == NET_OK && expected && memcmp(hash, expected, sizeof(hash)))
    {
        error = NET_CORRUPT;
        result = REPLY_HASH;
    }
    if (error == NET_OK && !file->isRom && fileExists(file->path))
    {
        char backup[200];
        snprintf(backup, sizeof(backup), "%s.bak", file->path);
        if (!fileCopy(file->path, backup))
        {
            error = NET_WRITE;
            result = REPLY_WRITE;
        }
    }
    if (error == NET_OK && !fileSwap(part, file->path))
    {
        error = NET_WRITE;
        result = REPLY_WRITE;
    }
    if (error != NET_OK)
        remove(part);
    if (error == NET_OK || result != REPLY_OK)
        reply(client, result);
    return error;
}

static NetError serve(int client, LanFile *file, uint32_t *total, NetTick tick)
{
    uint8_t header[HEADER_SIZE];
    NetError error = lanReadExact(client, header, sizeof(header), tick);
    if (error != NET_OK)
        return error;
    unsigned nameLength = header[6] | header[7] << 8;
    uint32_t size = header[8] | header[9] << 8 | header[10] << 16 | (uint32_t)header[11] << 24;
    if (memcmp(header, "GNSH", 4) || header[4] != 1 || !nameLength || nameLength >= sizeof(file->name))
    {
        reply(client, REPLY_HEADER);
        return NET_CORRUPT;
    }
    error = lanReadExact(client, (uint8_t *)file->name, nameLength, tick);
    if (error != NET_OK)
        return error;
    file->name[nameLength] = '\0';
    if (strlen(file->name) != nameLength || !safeName(file->name))
    {
        reply(client, REPLY_NAME);
        return NET_CORRUPT;
    }
    file->isRom = !strcasecmp(file->name + nameLength - 4, ".nds");
    if (!size || size > (file->isRom ? ROM_LIMIT : SAVE_LIMIT) || (file->isRom && size < 512))
    {
        reply(client, REPLY_SIZE);
        return NET_CORRUPT;
    }
    if (storageFreeBytes() < (uint64_t)size * (file->isRom ? 1 : 2) + MARGIN)
    {
        reply(client, REPLY_SPACE);
        return NET_SPACE;
    }
    destination(file);
    char part[200];
    snprintf(part, sizeof(part), "%s.part", file->path);
    transferred = 0;
    *total = size;
    return receiveBody(client, file, part, size, header[5] & 1 ? header + 12 : NULL, tick);
}

static void announce(int udp)
{
    char message[48];
    int length = snprintf(message, sizeof(message), LAN_BEACON "%s", profileName());
    struct sockaddr_in everyone = { .sin_family = AF_INET, .sin_port = htons(LAN_BEACON_PORT), .sin_addr.s_addr = 0xFFFFFFFF };
    sendto(udp, message, length, 0, (struct sockaddr *)&everyone, sizeof(everyone));
}

NetError lanReceive(LanFile *file, uint32_t *total, NetTick tick)
{
    int enabled = 1;
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0)
        return NET_CONNECT;
    struct sockaddr_in address = { .sin_family = AF_INET, .sin_port = htons(LAN_PORT), .sin_addr.s_addr = INADDR_ANY };
    NetError error = NET_CONNECT;
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) == 0 && listen(listener, 1) == 0)
    {
        ioctl(listener, FIONBIO, &enabled);
        int client = -1;
        int udp = socket(AF_INET, SOCK_DGRAM, 0);
        unsigned announced = frameCount - 60;
        error = NET_OK;
        while (error == NET_OK && (client = accept(listener, NULL, NULL)) < 0)
        {
            if (udp >= 0 && frameCount - announced >= 60)
            {
                announced = frameCount;
                announce(udp);
            }
            if (!tick())
                error = NET_CANCELLED;
            else
                swiWaitForVBlank();
        }
        if (udp >= 0)
            closesocket(udp);
        if (client >= 0)
        {
            ioctl(client, FIONBIO, &enabled);
            error = serve(client, file, total, tick);
            netWait(30, NULL);
            closesocket(client);
        }
    }
    closesocket(listener);
    return error;
}

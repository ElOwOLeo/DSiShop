#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <netinet/in.h>

#include <nds.h>
#include <mbedtls/sha256.h>

#include "config.h"
#include "d2d.h"
#include "lan.h"
#include "sync.h"

#define DISCOVERY_FRAMES (60 * 5)

static int compareOffers(const void *left, const void *right)
{
    return strcasecmp(((const Offer *)left)->name, ((const Offer *)right)->name);
}

static void listFolder(const char *folder, Offer *offers, int *count)
{
    DIR *directory = opendir(folder);
    if (!directory)
        return;
    struct dirent *entry;
    while (*count < MAX_OFFERS && (entry = readdir(directory)))
    {
        size_t length = strlen(entry->d_name);
        if (length < 5 || length >= sizeof(offers->name) || entry->d_name[0] == '.')
            continue;
        const char *extension = entry->d_name + length - 4;
        if (strcasecmp(extension, ".nds") && strcasecmp(extension, ".sav"))
            continue;
        bool plain = true;
        for (size_t i = 0; i < length; i++)
            plain = plain && entry->d_name[i] >= 32 && entry->d_name[i] <= 126;
        if (!plain)
            continue;
        Offer *offer = &offers[*count];
        snprintf(offer->name, sizeof(offer->name), "%.63s", entry->d_name);
        snprintf(offer->path, sizeof(offer->path), "%s/%.63s", folder, entry->d_name);
        struct stat info;
        if (stat(offer->path, &info) != 0 || !info.st_size)
            continue;
        offer->size = info.st_size;
        (*count)++;
    }
    closedir(directory);
}

int d2dListFiles(Offer *offers)
{
    int count = 0;
    listFolder(ROMS_DIR, offers, &count);
    listFolder(ROMS_DIR "/saves", offers, &count);
    qsort(offers, count, sizeof(offers[0]), compareOffers);
    return count;
}

static void addPeer(Peer *peers, int *count, uint32_t from, const char *name)
{
    char address[16];
    snprintf(address, sizeof(address), "%u.%u.%u.%u", (unsigned)(from & 255), (unsigned)(from >> 8 & 255),
        (unsigned)(from >> 16 & 255), (unsigned)(from >> 24));
    for (int i = 0; i < *count; i++)
        if (!strcmp(peers[i].address, address))
            return;
    if (*count == MAX_PEERS)
        return;
    strcpy(peers[*count].address, address);
    snprintf(peers[*count].name, sizeof(peers[*count].name), "%.23s", name);
    (*count)++;
}

NetError d2dDiscover(Peer *peers, int *count, NetTick tick)
{
    *count = 0;
    int udp = socket(AF_INET, SOCK_DGRAM, 0);
    if (udp < 0)
        return NET_CONNECT;
    struct sockaddr_in local = { .sin_family = AF_INET, .sin_port = htons(LAN_BEACON_PORT), .sin_addr.s_addr = INADDR_ANY };
    NetError error = bind(udp, (struct sockaddr *)&local, sizeof(local)) == 0 ? NET_OK : NET_CONNECT;
    int enabled = 1;
    ioctl(udp, FIONBIO, &enabled);
    unsigned since = frameCount;
    size_t prefix = strlen(LAN_BEACON);
    while (error == NET_OK && frameCount - since < DISCOVERY_FRAMES)
    {
        char message[48];
        struct sockaddr_in from;
        int fromSize = sizeof(from);
        int got = recvfrom(udp, message, sizeof(message) - 1, 0, (struct sockaddr *)&from, (void *)&fromSize);
        if (got > (int)prefix && !strncmp(message, LAN_BEACON, prefix))
        {
            message[got] = '\0';
            addPeer(peers, count, from.sin_addr.s_addr, message + prefix);
        }
        if (!tick())
            error = NET_CANCELLED;
        else
            swiWaitForVBlank();
    }
    closesocket(udp);
    return error;
}

NetError d2dHash(const Offer *offer, uint8_t *hash, NetTick tick)
{
    size_t capacity;
    uint8_t *buffer = lanBuffer(&capacity);
    FILE *input = fopen(offer->path, "rb");
    if (!input)
        return NET_WRITE;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    NetError error = NET_OK;
    size_t got;
    transferred = 0;
    while (error == NET_OK && (got = fread(buffer, 1, capacity, input)) > 0)
    {
        mbedtls_sha256_update(&sha, buffer, got);
        transferred += got;
        if (!tick())
            error = NET_CANCELLED;
    }
    if (error == NET_OK && (ferror(input) || transferred != offer->size))
        error = NET_WRITE;
    fclose(input);
    mbedtls_sha256_finish(&sha, hash);
    mbedtls_sha256_free(&sha);
    return error;
}

static NetError answer(int client, NetTick tick)
{
    uint8_t code;
    NetError error = lanReadExact(client, &code, 1, tick);
    if (error != NET_OK)
        return error;
    return !code ? NET_OK : code == 4 ? NET_SPACE : code == 5 ? NET_WRITE : NET_CORRUPT;
}

static NetError sendFile(int client, const Offer *offer, const uint8_t *hash, NetTick tick)
{
    size_t capacity, nameLength = strlen(offer->name);
    uint8_t *buffer = lanBuffer(&capacity);
    uint8_t header[44] = { 'G', 'N', 'S', 'H', 1, 1, nameLength, 0,
        offer->size, offer->size >> 8, offer->size >> 16, offer->size >> 24 };
    memcpy(header + 12, hash, 32);
    NetError error = lanWriteExact(client, header, sizeof(header), tick);
    if (error == NET_OK)
        error = lanWriteExact(client, (const uint8_t *)offer->name, nameLength, tick);
    if (error == NET_OK)
        error = answer(client, tick);
    if (error != NET_OK)
        return error;
    FILE *input = fopen(offer->path, "rb");
    if (!input)
        return NET_WRITE;
    transferred = 0;
    while (error == NET_OK && transferred < offer->size)
    {
        size_t length = offer->size - transferred < capacity ? offer->size - transferred : capacity;
        if (fread(buffer, 1, length, input) != length)
            error = NET_WRITE;
        else
            error = lanWriteExact(client, buffer, length, tick);
        if (error == NET_OK)
            transferred += length;
    }
    fclose(input);
    return error == NET_OK ? answer(client, tick) : error;
}

NetError d2dSend(const Offer *offer, const uint8_t *hash, const char *address, NetTick tick)
{
    unsigned part[4];
    if (sscanf(address, "%u.%u.%u.%u", &part[0], &part[1], &part[2], &part[3]) != 4)
        return NET_DNS;
    int client = socket(AF_INET, SOCK_STREAM, 0);
    if (client < 0)
        return NET_CONNECT;
    struct sockaddr_in peer = { .sin_family = AF_INET, .sin_port = htons(LAN_PORT) };
    peer.sin_addr.s_addr = part[0] | part[1] << 8 | part[2] << 16 | part[3] << 24;
    NetError error = NET_CONNECT;
    if (connect(client, (struct sockaddr *)&peer, sizeof(peer)) == 0)
    {
        int enabled = 1;
        ioctl(client, FIONBIO, &enabled);
        error = sendFile(client, offer, hash, tick);
    }
    closesocket(client);
    return error;
}

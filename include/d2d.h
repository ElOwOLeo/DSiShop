#pragma once
#include <stdint.h>

#include "net.h"

#define MAX_PEERS 4
#define MAX_OFFERS 64

typedef struct {
    char address[16];
    char name[24];
} Peer;

typedef struct {
    char name[64];
    char path[192];
    uint32_t size;
} Offer;

int d2dListFiles(Offer *offers);
NetError d2dDiscover(Peer *peers, int *count, NetTick tick);
NetError d2dHash(const Offer *offer, uint8_t *hash, NetTick tick);
NetError d2dSend(const Offer *offer, const uint8_t *hash, const char *address, NetTick tick);

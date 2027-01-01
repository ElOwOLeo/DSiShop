#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "net.h"

#define LAN_PORT 5000
#define LAN_BEACON_PORT 5001
#define LAN_BEACON "GNSHOP1|"

typedef struct {
    char name[64];
    char path[192];
    unsigned started;
    bool isRom;
} LanFile;

void lanAddress(char *out, size_t length);
uint8_t *lanBuffer(size_t *size);
NetError lanReadExact(int client, uint8_t *out, size_t length, NetTick tick);
NetError lanWriteExact(int client, const uint8_t *data, size_t length, NetTick tick);
NetError lanReceive(LanFile *file, uint32_t *total, NetTick tick);

#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "net.h"

#define LAN_PORT 5000

typedef struct {
    char name[64];
    char path[192];
    unsigned started;
    bool isRom;
} LanFile;

void lanAddress(char *out, size_t length);
NetError lanReceive(LanFile *file, uint32_t *total, NetTick tick);

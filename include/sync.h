#pragma once
#include <stdint.h>

#include "net.h"
#include "storage.h"

extern volatile uint32_t transferred;

NetError syncFetch(const char *relative, const char *path, uint32_t limit, uint32_t *crc, NetTick tick);
const char *syncDigest(void);
NetError syncStore(NetTick tick);
NetError syncDownload(const Game *game, NetTick tick);

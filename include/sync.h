#pragma once
#include <stdint.h>

#include "net.h"
#include "storage.h"

extern volatile uint32_t transferred;

NetError syncFetch(const char *relative, const char *path, uint32_t limit, uint32_t *crc, NetTick tick);
const char *syncDigest(void);
uint32_t syncFileSize(const char *path);
NetError syncResume(const char *relative, const char *part, uint32_t size, const char *crc, const char *sha256, NetTick tick);
NetError syncProbe(const char *baseUrl, NetTick tick);
NetError syncShot(const Game *game, int index, NetTick tick);
NetError syncStore(NetTick tick);
NetError syncDownload(const Game *game, NetTick tick);

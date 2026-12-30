#pragma once
#include <stdint.h>

#include "net.h"
#include "storage.h"

extern volatile uint32_t transferred;

NetError syncStore(NetTick tick);
NetError syncDownload(const Game *game, NetTick tick);

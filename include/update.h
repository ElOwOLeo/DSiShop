#pragma once
#include <stdbool.h>

#include "net.h"
#include "storage.h"

bool updateValidImage(const char *path);
const char *updateTarget(const char *self);
NetError updateCheck(UpdateInfo *info, NetTick tick);
NetError updateInstall(const UpdateInfo *info, const char *target, NetTick tick);

#pragma once
#include <stdbool.h>

void collectionLoad(void);
bool collectionSeen(const char *id);
void collectionMarkSeen(const char *id);
bool collectionFavorite(const char *file);
bool collectionToggleFavorite(const char *file);
int collectionRecentRank(const char *file);
void collectionTouchRecent(const char *file);

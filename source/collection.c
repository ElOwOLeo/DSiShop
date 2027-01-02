#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "collection.h"
#include "activity.h"
#include "config.h"
#include "maint.h"

#define CAPACITY 256
#define ITEM_SIZE 64

typedef struct {
    const char *path;
    int count;
    char items[CAPACITY][ITEM_SIZE];
} NameList;

static NameList seen = { .path = STORE_DIR "/seen.txt" };
static NameList favorites = { .path = STORE_DIR "/favorites.txt" };
static NameList recent = { .path = STORE_DIR "/recent.txt" };

static void load(NameList *list)
{
    char line[ITEM_SIZE + 2];
    list->count = 0;
    FILE *file = fopen(list->path, "r");
    if (!file)
        return;
    while (list->count < CAPACITY && fgets(line, sizeof(line), file))
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0])
            snprintf(list->items[list->count++], ITEM_SIZE, "%.63s", line);
    }
    fclose(file);
}

static bool store(const NameList *list)
{
    activityPulse();
    char temporary[128];
    snprintf(temporary, sizeof(temporary), "%s.tmp", list->path);
    FILE *file = fopen(temporary, "w");
    if (!file)
        return false;
    bool ok = true;
    for (int i = 0; i < list->count; i++)
        ok = fprintf(file, "%s\n", list->items[i]) > 0 && ok;
    ok = fclose(file) == 0 && ok;
    return ok && fileSwap(temporary, list->path);
}

static int find(const NameList *list, const char *name)
{
    for (int i = 0; i < list->count; i++)
        if (!strcasecmp(list->items[i], name))
            return i;
    return -1;
}

static void removeAt(NameList *list, int index)
{
    memmove(list->items[index], list->items[index + 1], (size_t)(list->count - index - 1) * ITEM_SIZE);
    list->count--;
}

static void prepend(NameList *list, const char *name)
{
    if (list->count == CAPACITY)
        list->count--;
    memmove(list->items[1], list->items[0], (size_t)list->count * ITEM_SIZE);
    snprintf(list->items[0], ITEM_SIZE, "%.63s", name);
    list->count++;
}

void collectionLoad(void)
{
    load(&seen);
    load(&favorites);
    load(&recent);
}

bool collectionSeen(const char *id)
{
    return find(&seen, id) >= 0;
}

void collectionMarkSeen(const char *id)
{
    if (collectionSeen(id))
        return;
    prepend(&seen, id);
    store(&seen);
}

bool collectionFavorite(const char *file)
{
    return find(&favorites, file) >= 0;
}

bool collectionToggleFavorite(const char *file)
{
    int index = find(&favorites, file);
    if (index >= 0)
        removeAt(&favorites, index);
    else
        prepend(&favorites, file);
    return store(&favorites);
}

int collectionRecentRank(const char *file)
{
    int index = find(&recent, file);
    return index < 0 ? CAPACITY : index;
}

void collectionTouchRecent(const char *file)
{
    int index = find(&recent, file);
    if (index >= 0)
        removeAt(&recent, index);
    prepend(&recent, file);
    store(&recent);
}

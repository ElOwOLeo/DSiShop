#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "collection.h"
#include "filters.h"
#include "library.h"
#include "storage.h"

static StoreSort storeOrder;
static ShelfSort shelfOrder;

bool filtersNextTag(const char **cursor, char *tag)
{
    *cursor += strspn(*cursor, ", ");
    size_t length = strcspn(*cursor, ",");
    if (!length)
        return false;
    snprintf(tag, TAG_SIZE, "%.*s", (int)(length < TAG_SIZE ? length : TAG_SIZE - 1), *cursor);
    *cursor += length;
    return true;
}

static bool hasTag(const Game *game, const char *wanted)
{
    char tag[TAG_SIZE];
    for (const char *cursor = game->tags; filtersNextTag(&cursor, tag);)
        if (!strcasecmp(tag, wanted))
            return true;
    return false;
}

static bool contains(const char *text, const char *part)
{
    size_t length = strlen(part);
    for (; *text; text++)
        if (!strncasecmp(text, part, length))
            return true;
    return !length;
}

static int compareGames(const void *left, const void *right)
{
    const Game *a = &games[*(const int *)left], *b = &games[*(const int *)right];
    int result = 0;
    if (storeOrder == STORE_SORT_RECENT)
        result = strcmp(b->addedDate, a->addedDate);
    else if (storeOrder == STORE_SORT_SIZE)
        result = (b->size > a->size) - (b->size < a->size);
    else if (storeOrder == STORE_SORT_UPDATES)
        result = (b->state == GAME_UPDATE) - (a->state == GAME_UPDATE);
    return result ? result : strcasecmp(a->name, b->name);
}

int filtersStore(int *out, int tab, const char *query, const char *tag, StoreSort sort)
{
    int count = 0;
    for (int i = 0; i < gameCount; i++)
    {
        const Game *game = &games[i];
        bool inTab = tab == 0 || (tab == 1 && game->state != GAME_NOT_INSTALLED) || (tab == 2 && game->state == GAME_UPDATE);
        bool found = contains(game->name, query) || contains(game->author, query) || contains(game->tags, query);
        if (inTab && found && (!tag[0] || hasTag(game, tag)))
            out[count++] = i;
    }
    storeOrder = sort;
    qsort(out, count, sizeof(out[0]), compareGames);
    return count;
}

static int compareShelf(const void *left, const void *right)
{
    const LibraryEntry *a = &library[*(const int *)left], *b = &library[*(const int *)right];
    int result = collectionFavorite(b->file) - collectionFavorite(a->file);
    if (!result && shelfOrder == SHELF_SORT_PLAYED)
        result = collectionRecentRank(a->file) - collectionRecentRank(b->file);
    if (!result && shelfOrder == SHELF_SORT_PLAYED)
        result = b->lastPlayed - a->lastPlayed;
    if (!result && shelfOrder == SHELF_SORT_SIZE)
        result = (b->size > a->size) - (b->size < a->size);
    return result ? result : strcasecmp(a->title, b->title);
}

static bool fromStore(const char *file)
{
    for (int i = 0; i < gameCount; i++)
        if (!strcasecmp(games[i].file, file))
            return true;
    return false;
}

int filtersShelf(int *out, ShelfFilter filter, ShelfSort sort)
{
    int count = 0;
    for (int i = 0; i < libraryCount; i++)
    {
        const char *file = library[i].file;
        if (filter == SHELF_ALL || (filter == SHELF_FAVORITES && collectionFavorite(file))
            || (filter == SHELF_STORE && fromStore(file)) || (filter == SHELF_OTHER && !fromStore(file)))
            out[count++] = i;
    }
    shelfOrder = sort;
    qsort(out, count, sizeof(out[0]), compareShelf);
    return count;
}

int filtersTags(char tags[MAX_TAGS][TAG_SIZE])
{
    int count = 0;
    char tag[TAG_SIZE];
    for (int i = 0; i < gameCount; i++)
        for (const char *cursor = games[i].tags; filtersNextTag(&cursor, tag);)
        {
            int found = 0;
            while (found < count && strcasecmp(tags[found], tag))
                found++;
            if (found == count && count < MAX_TAGS)
                strcpy(tags[count++], tag);
        }
    return count;
}

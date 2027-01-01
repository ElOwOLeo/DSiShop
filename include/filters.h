#pragma once
#include <stdbool.h>

#define MAX_TAGS 24
#define TAG_SIZE 16

typedef enum { STORE_SORT_NAME, STORE_SORT_RECENT, STORE_SORT_SIZE, STORE_SORT_UPDATES, STORE_SORT_COUNT } StoreSort;
typedef enum { SHELF_ALL, SHELF_FAVORITES, SHELF_STORE, SHELF_OTHER, SHELF_COUNT } ShelfFilter;
typedef enum { SHELF_SORT_PLAYED, SHELF_SORT_NAME, SHELF_SORT_SIZE, SHELF_SORT_COUNT } ShelfSort;

int filtersStore(int *out, int tab, const char *query, const char *tag, StoreSort sort);
int filtersShelf(int *out, ShelfFilter filter, ShelfSort sort);
int filtersTags(char tags[MAX_TAGS][TAG_SIZE]);
bool filtersNextTag(const char **cursor, char *tag);

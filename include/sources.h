#pragma once
#include <stdbool.h>
#include <stddef.h>

#define MAX_SOURCES 12
#define SOURCE_NAME_SIZE 32
#define SOURCE_URL_SIZE 160

typedef struct {
    char name[SOURCE_NAME_SIZE];
    char url[SOURCE_URL_SIZE];
} Source;

typedef void (*CacheVisitor)(const char *folder, void *context);

void sourcesLoad(void);
int sourcesCount(void);
int sourcesActive(void);
const Source *sourcesGet(int index);
const char *sourcesBaseUrl(void);
bool sourcesNormalize(const char *input, char *out, size_t size);
bool sourcesValidName(const char *name);
bool sourcesSetActive(int index);
int sourcesSave(int index, const char *name, const char *url);
bool sourcesRemove(int index);
void sourcesCachePath(char *out, size_t size, const char *relative);
void sourcesEachImageFolder(CacheVisitor visit, void *context);

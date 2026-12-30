#pragma once
#include <stdbool.h>

#define MAX_LIBRARY 128
#define TWILIGHT_PATH "sd:/twilight.nds"

typedef struct {
    char file[64];
    char title[64];
    bool lastPlayed;
} LibraryEntry;

extern LibraryEntry library[MAX_LIBRARY];
extern int libraryCount;

void libraryScan(void);
bool libraryLaunch(const char *path);

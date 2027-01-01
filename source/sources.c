#include <ctype.h>
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "config.h"
#include "maint.h"
#include "sources.h"

#define LIST_PATH STORE_DIR "/sources.txt"
#define ACTIVE_PATH STORE_DIR "/source.active"
#define SCHEME "https://"

static Source sources[MAX_SOURCES] = { { "GNShop Oficial", STORE_BASE_URL } };
static int count = 1, active;

bool sourcesNormalize(const char *input, char *out, size_t size)
{
    size_t length = strlen(input), scheme = strlen(SCHEME);
    if (length <= scheme || length + 2 > size || strncasecmp(input, SCHEME, scheme))
        return false;
    for (size_t i = 0; i < length; i++)
        if ((unsigned char)input[i] <= 32 || (unsigned char)input[i] > 126 || strchr("|?#\\", input[i]))
            return false;
    const char *host = input + scheme;
    size_t hostLength = strcspn(host, "/");
    if (!hostLength || hostLength > 127 || !memchr(host, '.', hostLength) || memchr(host, ':', hostLength) || memchr(host, '@', hostLength))
        return false;
    snprintf(out, size, SCHEME "%s%s", host, input[length - 1] == '/' ? "" : "/");
    for (size_t i = scheme; i < scheme + hostLength; i++)
        out[i] = tolower((unsigned char)out[i]);
    return true;
}

bool sourcesValidName(const char *name)
{
    return name[strspn(name, " ")] && !strpbrk(name, "|\r\n") && strlen(name) < SOURCE_NAME_SIZE;
}

static void prepareCache(void)
{
    static const char *const folders[] = { "", "icons", "covers", "shots" };
    for (int i = 0; i < 4; i++)
    {
        char path[192];
        sourcesCachePath(path, sizeof(path), folders[i]);
        mkdir(path, 0777);
    }
}

void sourcesLoad(void)
{
    char line[256];
    count = 1;
    active = 0;
    FILE *file = fopen(LIST_PATH, "r");
    while (file && count < MAX_SOURCES && fgets(line, sizeof(line), file))
    {
        line[strcspn(line, "\r\n")] = '\0';
        char *name = strncmp(line, "\xEF\xBB\xBF", 3) ? line : line + 3;
        char *url = strchr(name, '|');
        if (!url)
            continue;
        *url++ = '\0';
        if (sourcesValidName(name) && sourcesNormalize(url, sources[count].url, SOURCE_URL_SIZE))
        {
            snprintf(sources[count].name, SOURCE_NAME_SIZE, "%.31s", name);
            count++;
        }
    }
    if (file)
        fclose(file);
    file = fopen(ACTIVE_PATH, "r");
    if (!file)
        return;
    if (fgets(line, sizeof(line), file))
    {
        line[strcspn(line, "\r\n")] = '\0';
        for (int i = 1; i < count && !active; i++)
            if (!strcmp(sources[i].url, line))
                active = i;
    }
    fclose(file);
    prepareCache();
}

int sourcesCount(void)
{
    return count;
}

int sourcesActive(void)
{
    return active;
}

const Source *sourcesGet(int index)
{
    return &sources[index >= 0 && index < count ? index : 0];
}

const char *sourcesBaseUrl(void)
{
    return sources[active].url;
}

static bool writeList(void)
{
    FILE *file = fopen(LIST_PATH ".tmp", "w");
    if (!file)
        return false;
    bool ok = true;
    for (int i = 1; i < count; i++)
        ok = fprintf(file, "%s|%s\n", sources[i].name, sources[i].url) > 0 && ok;
    ok = fclose(file) == 0 && ok;
    return ok && fileSwap(LIST_PATH ".tmp", LIST_PATH);
}

bool sourcesSetActive(int index)
{
    if (index < 0 || index >= count)
        return false;
    active = index;
    prepareCache();
    FILE *file = fopen(ACTIVE_PATH, "w");
    if (!file)
        return false;
    bool ok = fputs(sources[active].url, file) >= 0;
    return fclose(file) == 0 && ok;
}

int sourcesSave(int index, const char *name, const char *url)
{
    Source entry;
    if (index == 0 || index >= count || !sourcesValidName(name) || !sourcesNormalize(url, entry.url, SOURCE_URL_SIZE))
        return -1;
    if (index < 0 && count == MAX_SOURCES)
        return -1;
    snprintf(entry.name, SOURCE_NAME_SIZE, "%s", name);
    int slot = index < 0 ? count : index;
    Source previous = sources[slot];
    sources[slot] = entry;
    if (index < 0)
        count++;
    if (writeList())
        return slot;
    sources[slot] = previous;
    if (index < 0)
        count--;
    return -1;
}

bool sourcesRemove(int index)
{
    if (index <= 0 || index >= count)
        return false;
    memmove(&sources[index], &sources[index + 1], (count - index - 1) * sizeof(Source));
    count--;
    if (active == index)
        sourcesSetActive(0);
    else if (active > index)
        active--;
    return writeList();
}

void sourcesCachePath(char *out, size_t size, const char *relative)
{
    if (!active)
    {
        snprintf(out, size, CACHE_DIR "/%s", relative);
        return;
    }
    uint32_t hash = 2166136261u;
    for (const char *next = sources[active].url; *next; next++)
        hash = (hash ^ (unsigned char)*next) * 16777619u;
    snprintf(out, size, CACHE_DIR "/src-%08lx/%s", (unsigned long)hash, relative);
}

static void visitImages(const char *root, CacheVisitor visit, void *context)
{
    static const char *const kinds[] = { "icons", "covers", "shots" };
    for (int i = 0; i < 3; i++)
    {
        char path[320];
        snprintf(path, sizeof(path), "%s/%s", root, kinds[i]);
        visit(path, context);
    }
}

void sourcesEachImageFolder(CacheVisitor visit, void *context)
{
    visitImages(CACHE_DIR, visit, context);
    DIR *directory = opendir(CACHE_DIR);
    if (!directory)
        return;
    struct dirent *entry;
    while ((entry = readdir(directory)))
        if (!strncmp(entry->d_name, "src-", 4))
        {
            char root[300];
            snprintf(root, sizeof(root), CACHE_DIR "/%s", entry->d_name);
            visitImages(root, visit, context);
        }
    closedir(directory);
}

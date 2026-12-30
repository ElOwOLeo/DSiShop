#include <stdio.h>
#include <string.h>

#include "art.h"
#include "storage.h"

#define SLOTS 8
#define DEBOUNCE 5

typedef struct {
    char key[72];
    bool valid;
    u16 pixels[32 * 32];
    u32 used;
} Slot;

static Slot slots[SLOTS];
static u16 cover[128 * 96];
static char coverKey[48], wantedKey[48];
static bool coverValid;
static int wait, budget;
static u32 frame;

void artFrame(void)
{
    frame++;
    budget = 1;
    if (wait > 0)
        wait--;
}

void artReset(void)
{
    memset(slots, 0, sizeof(slots));
    coverKey[0] = wantedKey[0] = '\0';
}

static bool bannerIcon(const char *file, u16 *pixels)
{
    char path[160];
    u32 offset = 0;
    u8 tiles[512];
    u16 palette[16];
    snprintf(path, sizeof(path), ROMS_DIR "/%s", file);
    FILE *rom = fopen(path, "rb");
    if (!rom)
        return false;
    bool ok = !fseek(rom, 0x68, SEEK_SET) && fread(&offset, 4, 1, rom) == 1 && offset
        && !fseek(rom, offset + 0x20, SEEK_SET) && fread(tiles, 1, sizeof(tiles), rom) == sizeof(tiles)
        && fread(palette, 2, 16, rom) == 16;
    fclose(rom);
    for (int i = 0; ok && i < 1024; i++)
    {
        int index = tiles[i / 2] >> (i & 1) * 4 & 15;
        int x = (i / 64 % 4) * 8 + i % 8;
        int y = (i / 256) * 8 + i / 8 % 8;
        pixels[y * 32 + x] = index ? palette[index] | BIT(15) : 0;
    }
    return ok;
}

const u16 *artIcon(const char *id, const char *file)
{
    char key[72];
    Slot *oldest = &slots[0];
    snprintf(key, sizeof(key), "%s", id ? id : file);
    for (int i = 0; i < SLOTS; i++)
    {
        if (!strcmp(slots[i].key, key))
        {
            slots[i].used = frame;
            return slots[i].valid ? slots[i].pixels : NULL;
        }
        if (slots[i].used < oldest->used)
            oldest = &slots[i];
    }
    if (budget <= 0)
        return NULL;
    budget--;
    strcpy(oldest->key, key);
    oldest->used = frame;
    oldest->valid = (id && storageLoadImage("icons", id, oldest->pixels, 1024)) || (file && bannerIcon(file, oldest->pixels));
    return oldest->valid ? oldest->pixels : NULL;
}

const u16 *artCover(const char *id)
{
    if (strcmp(id, wantedKey))
    {
        snprintf(wantedKey, sizeof(wantedKey), "%s", id);
        wait = DEBOUNCE;
    }
    if (!wait && strcmp(coverKey, wantedKey))
    {
        strcpy(coverKey, wantedKey);
        coverValid = storageLoadImage("covers", id, cover, 128 * 96);
    }
    return coverValid && !strcmp(coverKey, id) ? cover : NULL;
}

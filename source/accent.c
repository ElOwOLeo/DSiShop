#include <string.h>

#include "accent.h"

#define SLOTS 8
#define HUES 6
#define PIXELS (128 * 96)

typedef struct {
    char key[16];
    bool dark;
    u16 color;
} Slot;

static Slot slots[SLOTS];
static int oldest;

static u16 dominant(const u16 *pixels, bool dark, u16 fallback)
{
    unsigned weight[HUES] = { 0 }, red[HUES] = { 0 }, green[HUES] = { 0 }, blue[HUES] = { 0 };
    for (int i = 0; i < PIXELS; i += 5)
    {
        int r = pixels[i] & 31, g = pixels[i] >> 5 & 31, b = pixels[i] >> 10 & 31;
        int high = r > g ? (r > b ? r : b) : (g > b ? g : b);
        int low = r < g ? (r < b ? r : b) : (g < b ? g : b);
        int chroma = high - low;
        if (chroma < 6 || high < 8)
            continue;
        int hue = high == r ? (g >= b ? 0 : 5) : high == g ? (r >= b ? 1 : 2) : (g >= r ? 3 : 4);
        weight[hue] += chroma;
        red[hue] += r * chroma;
        green[hue] += g * chroma;
        blue[hue] += b * chroma;
    }
    int best = 0;
    for (int i = 1; i < HUES; i++)
        if (weight[i] > weight[best])
            best = i;
    if (!weight[best])
        return fallback;
    int r = red[best] / weight[best], g = green[best] / weight[best], b = blue[best] / weight[best];
    int light = (r * 5 + g * 9 + b * 2) >> 4;
    if (dark && light < 15)
    {
        int mix = (15 - light) * 32 / (31 - light);
        r += (31 - r) * mix >> 5;
        g += (31 - g) * mix >> 5;
        b += (31 - b) * mix >> 5;
    }
    else if (!dark && light > 17)
    {
        r = r * 17 / light;
        g = g * 17 / light;
        b = b * 17 / light;
    }
    return RGB15(r, g, b) | BIT(15);
}

u16 accentFromCover(const char *key, const u16 *pixels, bool dark, u16 fallback)
{
    for (int i = 0; i < SLOTS; i++)
        if (slots[i].key[0] && slots[i].dark == dark && !strncmp(slots[i].key, key, sizeof(slots[i].key) - 1))
            return slots[i].color;
    if (!pixels || !key[0])
        return fallback;
    Slot *slot = &slots[oldest];
    oldest = (oldest + 1) % SLOTS;
    strncpy(slot->key, key, sizeof(slot->key) - 1);
    slot->dark = dark;
    slot->color = dominant(pixels, dark, fallback);
    return slot->color;
}

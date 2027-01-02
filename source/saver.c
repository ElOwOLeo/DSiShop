#include <stdio.h>
#include <string.h>
#include <time.h>

#include <nds.h>

#include "ambient.h"
#include "art.h"
#include "gfx.h"
#include "library.h"
#include "net.h"
#include "saver.h"
#include "storage.h"

#define BLACK BIT(15)
#define FLOATING 6
#define RAIN 40

static void digit(int x, int y, int value, u16 color)
{
    static const u8 segments[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };
    static const u8 shape[7][4] = { { 4, 0, 16, 4 }, { 20, 4, 4, 16 }, { 20, 24, 4, 16 }, { 4, 40, 16, 4 }, { 0, 24, 4, 16 }, { 0, 4, 4, 16 }, { 4, 20, 16, 4 } };
    for (int i = 0; i < 7; i++)
        if (segments[value] >> i & 1)
            gfxRect(x + shape[i][0], y + shape[i][1], shape[i][2], shape[i][3], color);
}

static void clockFace(int y, u16 color)
{
    static time_t seconds;
    static unsigned read;
    if (!seconds || frameCount - read >= 60)
    {
        read = frameCount;
        seconds = time(NULL);
    }
    const struct tm *clock = localtime(&seconds);
    if (!clock)
        return;
    digit(60, y, clock->tm_hour / 10 % 10, color);
    digit(90, y, clock->tm_hour % 10, color);
    if (frameCount / 60 & 1)
    {
        gfxRect(125, y + 12, 5, 5, color);
        gfxRect(125, y + 28, 5, 5, color);
    }
    digit(142, y, clock->tm_min / 10, color);
    digit(172, y, clock->tm_min % 10, color);
}

static void rain(void)
{
    for (int i = 0; i < RAIN; i++)
    {
        int x = i * 97 % 256, speed = 1 + i % 3;
        int y = (i * 61 + frameCount * speed / 2) % 192;
        gfxRect(x, y, 1 + (speed == 3), 1 + speed, speed == 3 ? WHITE : COLOR(120, 140, 200));
    }
}

static int bounce(int position, int span)
{
    position %= span * 2;
    return position < span ? position : span * 2 - position;
}

static void icons(void)
{
    for (int i = 0; i < FLOATING && i < libraryCount; i++)
    {
        const Game *game = NULL;
        for (int j = 0; j < gameCount && !game; j++)
            if (!strcmp(games[j].file, library[i].file))
                game = &games[j];
        const u16 *pixels = artIcon(game ? game->id : NULL, library[i].file);
        if (pixels)
            gfxImageScaled(bounce(i * 83 + frameCount * (2 + i % 3) / 4, 224), bounce(i * 47 + frameCount * (1 + i % 2) / 3, 160), 32, 32, 32, pixels);
    }
}

void saverDraw(SaverStyle style)
{
    char text[24];
    unsigned battery = pmGetBatteryState();
    for (int screen = 0; screen < 2; screen++)
    {
        gfxTarget(screen);
        gfxOffset(0);
        gfxRect(0, 0, 256, 192, BLACK);
        if (style == SAVER_STARS)
            rain();
        if (style == SAVER_ICONS && screen == SCREEN_BOTTOM)
            icons();
        if (screen == SCREEN_TOP)
        {
            u16 color = style == SAVER_BLACK ? COLOR(90, 90, 100) : WHITE;
            clockFace(64 + (int)(frameCount / 600 % 5) * 4, color);
            snprintf(text, sizeof(text), "%u%%%s", (unsigned)(PM_BATT_LEVEL(battery) * 100 / 15), battery & PM_BATT_CHARGING ? " +" : "");
            gfxText(128 - gfxTextWidth(text) / 2, 140, text, color, 120);
        }
    }
    gfxPresent(3);
}

static int root(int value)
{
    int result = 0;
    while ((result + 1) * (result + 1) <= value)
        result++;
    return result;
}

void irisClose(void)
{
    for (int step = 1; step <= 15; step++)
    {
        int radius = 160 - step * 160 / 15;
        for (int screen = 0; screen < 2; screen++)
        {
            gfxTarget(screen);
            gfxOffset(0);
            for (int y = 0; y < 192; y++)
            {
                int dy = y - 96, square = radius * radius - dy * dy;
                int half = square > 0 ? root(square) : 0;
                if (half < 128)
                {
                    gfxRect(0, y, 128 - half, 1, BLACK);
                    gfxRect(128 + half, y, 128 - half, 1, BLACK);
                }
            }
        }
        gfxPresent(3);
    }
}

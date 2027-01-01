#include <stdio.h>
#include <stdlib.h>

#include "gfx.h"
#include "profile.h"
#include "sfx.h"
#include "storage.h"
#include "wait.h"

#define BUBBLES 5

static int bubbleX[BUBBLES], bubbleY[BUBBLES];
static int jump, stars, crate, star, previousRecord;

static void spawn(int i)
{
    bubbleX[i] = 8 + i * 48 + rand() % 24;
    bubbleY[i] = 440 + rand() % 60;
}

void waitReset(void)
{
    for (int i = 0; i < BUBBLES; i++)
        spawn(i);
    jump = stars = 0;
    previousRecord = profileStarRecord();
    crate = 260;
    star = 380;
}

void waitInput(void)
{
    u32 keys = keysDown();
    touchPosition point = { 0 };
    bool touched = keys & KEY_TOUCH;
    if (touched)
        touchRead(&point);
    for (int i = 0; touched && i < BUBBLES; i++)
        if (abs(point.px - bubbleX[i] - 9) < 14 && abs(point.py - bubbleY[i] / 4 - 9) < 14)
        {
            sfxNote(i, settings.sound);
            spawn(i);
            return;
        }
    if (!jump && ((keys & KEY_A) || (touched && point.py < 144)))
        jump = 24;
}

void waitDraw(int percent)
{
    for (int i = 0; i < BUBBLES; i++)
    {
        bubbleY[i] -= 2 + i % 2;
        if (bubbleY[i] < 160)
            spawn(i);
        gfxRound(bubbleX[i], bubbleY[i] / 4, 18, 18, theme->accent);
        gfxRound(bubbleX[i] + 2, bubbleY[i] / 4 + 2, 14, 14, theme->selected);
        gfxRect(bubbleX[i] + 5, bubbleY[i] / 4 + 4, 3, 3, COLOR(255, 255, 255));
    }
    if (percent < 0)
        return;
    int x = 12 + percent * 216 / 100;
    int lift = jump ? jump * (24 - jump) / 8 : 0;
    int y = 48 - lift;
    crate = crate < 8 ? 300 : crate - 2;
    star = star < 8 ? 420 : star - 2;
    if (crate < 244)
        gfxRect(crate, 55, 7, 7, AMBER);
    if (star < 244)
    {
        gfxRect(star + 2, 40, 2, 6, AMBER);
        gfxRect(star, 42, 6, 2, AMBER);
        if (abs(star - x - 6) < 8 && lift > 8)
        {
            stars++;
            profileReportStars(stars);
            if (previousRecord && stars > previousRecord)
                profileUnlock(ACH_STARS);
            star = 420;
            sfxNote(4, settings.sound);
        }
    }
    gfxRound(x, y, 14, 14, theme->accent);
    gfxRect(x + 7, y + 4, 2, 3, COLOR(255, 255, 255));
    gfxRect(x + 11, y + 4, 2, 3, COLOR(255, 255, 255));
    if (jump)
        jump--;
    char text[32];
    snprintf(text, sizeof(text), "* %d / %d", stars, profileStarRecord());
    gfxText(244 - gfxTextWidth(text), 100, text, AMBER, 80);
}

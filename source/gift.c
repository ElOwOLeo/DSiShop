#include <stdlib.h>

#include "effects.h"
#include "gfx.h"
#include "gift.h"
#include "net.h"
#include "sfx.h"
#include "storage.h"

#define BURST 24
#define REVEAL 30
#define READY 60
#define CENTER 128
#define BASE 142

static bool started, burst;
static unsigned openedAt;

void giftReset(void)
{
    started = burst = false;
}

void giftOpen(void)
{
    if (started)
        return;
    started = true;
    openedAt = frameCount;
}

bool giftStarted(void)
{
    return started;
}

static int elapsed(void)
{
    return started ? (int)(frameCount - openedAt) : 0;
}

bool giftRevealed(void)
{
    return started && elapsed() >= READY;
}

bool giftHit(int x, int y)
{
    return x >= 68 && x < 188 && y >= 56 && y < 156;
}

int giftGlow(void)
{
    int time = elapsed() - BURST;
    if (!started || time < 0 || time >= 24)
        return 0;
    return time < 6 ? time + 2 : (24 - time) * 7 / 18;
}

static void sparkles(void)
{
    static const u8 spots[6][2] = { { 56, 60 }, { 196, 52 }, { 44, 112 }, { 212, 104 }, { 72, 36 }, { 180, 138 } };
    for (int i = 0; i < 6; i++)
    {
        int phase = (frameCount / 4 + i * 5) & 15;
        if (phase > 6)
            continue;
        int size = phase < 4 ? phase + 1 : 7 - phase;
        gfxRect(spots[i][0] - size, spots[i][1], size * 2 + 1, 1, AMBER);
        gfxRect(spots[i][0], spots[i][1] - size, 1, size * 2 + 1, AMBER);
    }
}

static void body(int centerX, int width, int height)
{
    int x = centerX - width / 2, y = BASE - height;
    gfxRound(x + 3, y + 3, width, height, SHADOW);
    gfxRound(x, y, width, height, theme->accent);
    gfxRect(centerX - 6, y, 12, height, WHITE);
}

static void lid(int centerX, int centerY, int angle)
{
    int cosine = cosLerp(angle), sine = sinLerp(angle);
    for (int column = -11; column < 11; column++)
    {
        int reach = column * 4 + 2;
        int x = centerX + (reach * cosine >> 12) - 2;
        int y = centerY + (reach * sine >> 12) - 7;
        gfxRect(x, y, 5, 14, column >= -2 && column < 2 ? WHITE : theme->accent);
        gfxRect(x, y + 12, 5, 2, SHADOW);
    }
    int topX = centerX + (10 * sine >> 12), topY = centerY - (10 * cosine >> 12);
    gfxRound(topX - 16, topY - 6, 15, 11, WHITE);
    gfxRound(topX + 1, topY - 6, 15, 11, WHITE);
    gfxRound(topX - 5, topY - 3, 10, 9, AMBER);
}

static void reveal(const u16 *icon, int time)
{
    static const u8 sizes[10] = { 12, 32, 54, 70, 76, 68, 60, 62, 67, 64 };
    int step = (time - REVEAL) / 3;
    int size = sizes[step > 9 ? 9 : step];
    gfxCard(CENTER - size / 2 - 4, 56 - size / 2, size + 8, size + 8, CARD);
    if (icon)
        gfxImageScaled(CENTER - size / 2, 60 - size / 2, size, 32, 32, icon);
    else
        gfxBold(CENTER - 3, 55, "?", INK, 12);
}

void giftDraw(const u16 *icon)
{
    int time = elapsed();
    if (!started)
    {
        int lift = abs(sinLerp(frameCount * 384 & 32767)) * 7 >> 12;
        sparkles();
        body(CENTER, 80, 56 + (lift > 1));
        lid(CENTER, BASE - 62 - lift, 0);
        return;
    }
    if (time < BURST)
    {
        int squash = time < 16 ? time / 2 : (BURST - time);
        int shake = time & 4 ? 2 : -2;
        body(CENTER + shake, 80 + squash, 56 - squash);
        lid(CENTER + shake, BASE - 62 + squash, 0);
        return;
    }
    if (!burst)
    {
        burst = true;
        confettiStart();
        sfxPlay(SFX_FANFARE, settings.sound);
    }
    int flight = time - BURST;
    if (time < READY)
        body(CENTER, 80, 56);
    if (flight < 40)
        lid(CENTER + flight * 3, BASE - 62 - flight * 6 + flight * flight / 16, flight * 500);
    if (time >= REVEAL)
        reveal(icon, time);
}

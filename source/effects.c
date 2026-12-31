#include <stdlib.h>

#include "effects.h"
#include "gfx.h"

#define PIECES 48

static int x[PIECES], y[PIECES], speed[PIECES], life;

void confettiStart(void)
{
    for (int i = 0; i < PIECES; i++)
    {
        x[i] = rand() % 252;
        y[i] = -(rand() % 80) * 4;
        speed[i] = 6 + rand() % 7;
    }
    life = 120;
}

void confettiDraw(void)
{
    if (!life)
        return;
    life--;
    const u16 colors[6] = { AMBER, CORAL, BLUE, GREEN, COLOR(250, 204, 21), COLOR(236, 72, 153) };
    for (int i = 0; i < PIECES; i++)
    {
        y[i] += speed[i];
        gfxRect(x[i] + ((y[i] >> 4) + i) % 5, y[i] / 4, 3, i % 2 ? 5 : 3, colors[i % 6]);
    }
}

static int puff;

void puffStart(void)
{
    puff = 20;
}

void puffDraw(void)
{
    static const s8 side[8][2] = { { -3, 0 }, { -2, -2 }, { 0, -3 }, { 2, -2 }, { 3, 0 }, { 2, 2 }, { 0, 3 }, { -2, 2 } };
    if (!puff)
        return;
    int spread = 21 - puff--;
    for (int i = 0; i < 8; i++)
        gfxRound(122 + side[i][0] * spread, 90 + side[i][1] * spread, 4 + puff / 2 + 6, 4 + puff / 2 + 6, theme->border);
}

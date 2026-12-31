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
    const u16 colors[4] = { AMBER, CORAL, BLUE, GREEN };
    for (int i = 0; i < PIECES; i++)
    {
        y[i] += speed[i];
        gfxRect(x[i] + ((y[i] >> 4) + i) % 5, y[i] / 4, 3, i % 2 ? 5 : 3, colors[i % 4]);
    }
}

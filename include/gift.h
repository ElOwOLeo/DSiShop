#pragma once
#include <nds.h>

void giftReset(void);
void giftOpen(void);
bool giftStarted(void);
bool giftRevealed(void);
bool giftHit(int x, int y);
int giftGlow(void);
void giftDraw(const u16 *icon);

#pragma once
#include <nds.h>

#define COLOR(r, g, b) (RGB15((r) >> 3, (g) >> 3, (b) >> 3) | BIT(15))
#define SKY COLOR(232, 246, 255)
#define CYAN COLOR(0, 170, 220)
#define WHITE COLOR(255, 255, 255)
#define INK COLOR(35, 50, 70)
#define GRAY COLOR(150, 162, 175)
#define SHADOW COLOR(190, 210, 225)
#define GREEN COLOR(35, 165, 80)
#define AMBER COLOR(240, 140, 0)
#define CORAL COLOR(230, 75, 70)
#define BLUE COLOR(35, 110, 220)

typedef enum { SCREEN_TOP, SCREEN_BOTTOM } Screen;

void gfxInit(void);
void gfxTarget(Screen screen);
void gfxRect(int x, int y, int width, int height, u16 color);
void gfxOffset(int x);
void gfxClip(int top, int bottom);
void gfxRound(int x, int y, int width, int height, u16 color);
void gfxCard(int x, int y, int width, int height, u16 color);
void gfxImage(int x, int y, int width, int height, const u16 *pixels);
void gfxText(int x, int y, const char *text, u16 color, int maxWidth);
int gfxWrap(int x, int y, const char *text, u16 color, int width, int maxLines);
int gfxTextWidth(const char *text);
void gfxPresent(void);

#pragma once
#include <nds.h>

#define COLOR(r, g, b) (RGB15((r) >> 3, (g) >> 3, (b) >> 3) | BIT(15))

typedef struct {
    u16 top, bottom, pattern, card, border, shadow, text, muted, accent, selected, library, twilight, warning, danger, action, bar;
} ThemePalette;

extern const ThemePalette *theme;

#define SKY theme->top
#define CYAN theme->bar
#define WHITE COLOR(255, 255, 255)
#define INK theme->text
#define GRAY theme->muted
#define SHADOW theme->shadow
#define CARD theme->card
#define GREEN theme->library
#define AMBER theme->warning
#define CORAL theme->danger
#define BLUE theme->action

typedef enum { THEME_LIGHT, THEME_DARK, THEME_AUTO, THEME_EMERALD, THEME_SUNSET, THEME_PURPLE, THEME_COUNT } ThemeMode;

void gfxTheme(int mode, bool night, int accent);
bool gfxThemeIsDark(void);
void gfxScene(int phase, int minutes, bool festive);
int gfxScroll(int x, int y, const char *text, u16 color, int width, int first, int count);
void gfxLogo(int x, int y, unsigned frame);
void gfxBackground(unsigned frame);
void gfxButton(int x, int y, int width, int height, u16 color, bool pressed);
void gfxBold(int x, int y, const char *text, u16 color, int maxWidth);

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
void gfxPresent(int screens);
void gfxImageScaled(int x, int y, int size, int width, int height, const u16 *pixels);

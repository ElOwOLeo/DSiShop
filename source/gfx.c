#include <string.h>

#include "font_data.h"
#include "gfx.h"

#define PIXELS (SCREEN_WIDTH * SCREEN_HEIGHT)
#define HOT __attribute__((section(".itcm"), long_call, target("arm"), optimize("O3")))

static u16 backdrop[PIXELS] __attribute__((aligned(32)));
static bool backdropReady;

static u16 buffers[2][PIXELS] __attribute__((aligned(32)));
static u16 *target = buffers[0];
static int backgrounds[2];

void gfxInit(void)
{
    videoSetMode(MODE_5_2D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);
    lcdMainOnTop();
    backgrounds[0] = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    backgrounds[1] = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
}

void gfxTarget(Screen screen)
{
    target = buffers[screen];
}

static int offset, clipTop, clipBottom = SCREEN_HEIGHT;

void gfxOffset(int x)
{
    offset = x;
}

void gfxClip(int top, int bottom)
{
    clipTop = top;
    clipBottom = bottom;
}

HOT void gfxRect(int x, int y, int width, int height, u16 color)
{
    int left = x + offset < 0 ? 0 : x + offset;
    int right = x + offset + width > SCREEN_WIDTH ? SCREEN_WIDTH : x + offset + width;
    int bottom = y + height > clipBottom ? clipBottom : y + height;
    u32 pair = color | (u32)color << 16;
    for (int row = y < clipTop ? clipTop : y; row < bottom; row++)
    {
        u16 *out = target + row * SCREEN_WIDTH + left;
        int count = right - left;
        if (count > 0 && ((uintptr_t)out & 2))
            *out++ = color, count--;
        for (; count >= 2; count -= 2, out += 2)
            *(u32 *)out = pair;
        if (count > 0)
            *out = color;
    }
}

void gfxRound(int x, int y, int width, int height, u16 color)
{
    static const int inset[4] = { 4, 2, 1, 1 };
    for (int i = 0; i < 4; i++)
    {
        gfxRect(x + inset[i], y + i, width - 2 * inset[i], 1, color);
        gfxRect(x + inset[i], y + height - 1 - i, width - 2 * inset[i], 1, color);
    }
    gfxRect(x, y + 4, width, height - 8, color);
}

static const ThemePalette light = {
    COLOR(244, 248, 252), COLOR(221, 234, 248), COLOR(206, 222, 242), COLOR(255, 255, 255), COLOR(214, 226, 242), COLOR(199, 214, 232),
    COLOR(30, 41, 59), COLOR(100, 116, 139), COLOR(14, 165, 233), COLOR(218, 242, 255), COLOR(16, 185, 129), COLOR(99, 102, 241),
    COLOR(240, 140, 0), COLOR(230, 75, 70), COLOR(14, 140, 220), COLOR(14, 165, 233) };

static const ThemePalette dark = {
    COLOR(17, 24, 39), COLOR(30, 41, 59), COLOR(44, 58, 82), COLOR(31, 41, 55), COLOR(51, 65, 85), COLOR(10, 14, 24),
    COLOR(241, 245, 249), COLOR(148, 163, 184), COLOR(56, 189, 248), COLOR(40, 68, 96), COLOR(5, 150, 105), COLOR(129, 140, 248),
    COLOR(217, 119, 6), COLOR(220, 70, 70), COLOR(2, 132, 199), COLOR(12, 74, 110) };

static u16 mix(u16 from, u16 to, int step, int steps);

static const ThemePalette extras[3] = {
    { COLOR(6, 40, 32), COLOR(10, 62, 50), COLOR(20, 86, 68), COLOR(14, 56, 46), COLOR(30, 96, 76), COLOR(3, 24, 20),
      COLOR(236, 253, 245), COLOR(150, 200, 180), COLOR(52, 211, 153), COLOR(22, 88, 70), COLOR(5, 150, 105), COLOR(79, 110, 220),
      COLOR(217, 119, 6), COLOR(220, 70, 70), COLOR(13, 148, 110), COLOR(6, 95, 70) },
    { COLOR(255, 241, 230), COLOR(255, 214, 190), COLOR(250, 196, 170), COLOR(255, 252, 248), COLOR(246, 206, 184), COLOR(228, 180, 160),
      COLOR(72, 36, 30), COLOR(140, 92, 82), COLOR(234, 88, 60), COLOR(255, 228, 214), COLOR(22, 150, 100), COLOR(140, 90, 200),
      COLOR(217, 119, 6), COLOR(210, 55, 60), COLOR(224, 92, 52), COLOR(224, 92, 52) },
    { COLOR(30, 18, 52), COLOR(52, 32, 84), COLOR(72, 48, 112), COLOR(46, 30, 74), COLOR(82, 58, 122), COLOR(18, 10, 32),
      COLOR(245, 240, 255), COLOR(180, 166, 214), COLOR(168, 120, 245), COLOR(72, 46, 120), COLOR(5, 150, 105), COLOR(99, 102, 241),
      COLOR(217, 119, 6), COLOR(220, 70, 100), COLOR(124, 82, 210), COLOR(88, 50, 160) } };

static ThemePalette palette;
const ThemePalette *theme = &palette;
static bool darkTheme;
static int scenePhase = 1, sceneMinutes = 720;
static bool sceneFestive;

void gfxTheme(int mode, bool night, int accent)
{
    static const u16 accents[5] = { COLOR(14, 165, 233), COLOR(16, 185, 129), COLOR(244, 98, 90), COLOR(147, 110, 230), COLOR(230, 150, 10) };
    if (mode >= THEME_EMERALD && mode < THEME_COUNT)
    {
        palette = extras[mode - THEME_EMERALD];
        darkTheme = mode != THEME_SUNSET;
    }
    else
    {
        darkTheme = mode == THEME_DARK || (mode == THEME_AUTO && night);
        palette = darkTheme ? dark : light;
        u16 color = accents[accent % 5];
        palette.accent = palette.bar = palette.action = color;
        palette.selected = mix(color, palette.card, 4, 5);
    }
    backdropReady = false;
}

bool gfxThemeIsDark(void)
{
    return darkTheme;
}

void gfxScene(int phase, int minutes, bool festive)
{
    if (phase != scenePhase)
        backdropReady = false;
    scenePhase = phase;
    sceneMinutes = minutes;
    sceneFestive = festive;
}

static u16 mix(u16 from, u16 to, int step, int steps)
{
    int result = BIT(15);
    for (int shift = 0; shift < 15; shift += 5)
    {
        int a = from >> shift & 31, b = to >> shift & 31;
        result |= (a + (b - a) * step / steps) << shift;
    }
    return result;
}

static void decorate(unsigned frame)
{
    if (scenePhase == 3)
    {
        for (int i = 0; i < 24; i++)
            if ((frame / 16 + i) % 7)
                gfxRect((i * 53 + frame / 64) % 256 - offset, 22 + i * 37 % 150, 1 + (i % 5 == 0), 1 + (i % 5 == 0), COLOR(210, 220, 255));
        int moon = 16 + (sceneMinutes + 300) % 1440 * 212 / 720;
        gfxRound(moon - offset, 26, 13, 13, COLOR(232, 236, 255));
        gfxRound(moon + 4 - offset, 24, 11, 11, mix(COLOR(12, 20, 56), theme->top, 1, 2));
        int shot = frame % 900;
        if (shot < 30)
            for (int i = 0; i < 6; i++)
                gfxRect(30 + shot * 6 - i * 4 - offset, 30 + shot * 2 - i, 3, 1, i ? theme->muted : WHITE);
        return;
    }
    int sun = 16 + (sceneMinutes - 300) * 212 / 900;
    gfxRound(sun - offset, 28, 14, 14, scenePhase == 1 ? COLOR(255, 224, 90) : COLOR(255, 160, 80));
    u16 cloud = mix(WHITE, theme->top, 1, 2);
    for (int i = 0; i < 3; i++)
    {
        int x = (int)((i * 110 + frame / (7 + i * 4)) % 320) - 48 - offset, y = 34 + i * 52;
        gfxRound(x, y + 5, 42, 10, cloud);
        gfxRound(x + 8, y, 22, 14, cloud);
    }
}

void gfxBackground(unsigned frame)
{
    if (!backdropReady)
    {
        static const u16 sky[4][2] = { { COLOR(122, 132, 210), COLOR(255, 190, 150) }, { COLOR(110, 190, 250), COLOR(214, 240, 255) },
            { COLOR(110, 70, 150), COLOR(255, 140, 80) }, { COLOR(8, 14, 44), COLOR(30, 48, 100) } };
        u16 upper = mix(sky[scenePhase][0], theme->top, 1, 2), lower = mix(sky[scenePhase][1], theme->bottom, 1, 2);
        for (int i = 0; i < PIXELS; i++)
            backdrop[i] = mix(upper, lower, i / SCREEN_WIDTH / 16, SCREEN_HEIGHT / 16);
        backdropReady = true;
    }
    memcpy(target, backdrop, sizeof(backdrop));
    decorate(frame);
    if (sceneFestive)
        for (int i = 0; i < 18; i++)
        {
            static const u16 colors[3] = { COLOR(250, 204, 21), COLOR(236, 72, 153), COLOR(56, 189, 248) };
            gfxRect((i * 71 + frame / 9) % 256 - offset, (i * 43 + frame / 3) % 192, 2, 3, colors[i % 3]);
        }
}

void gfxCard(int x, int y, int width, int height, u16 color)
{
    gfxRound(x + 2, y + 2, width, height, theme->shadow);
    gfxRound(x, y, width, height, theme->border);
    gfxRound(x + 1, y + 1, width - 2, height - 2, color);
}

void gfxButton(int x, int y, int width, int height, u16 color, bool pressed)
{
    u16 shade = mix(color, BIT(15), 1, 3);
    int top = y + (pressed ? 1 : 0);
    gfxRound(x, y + 3, width, height - 3, shade);
    gfxRound(x, top, width, height - 3, color);
    gfxRect(x + 4, top + 1, width - 8, 1, mix(color, 0xFFFF, 1, 3));
}

HOT void gfxImageScaled(int x, int y, int size, int width, int height, const u16 *pixels)
{
    int drawWidth = size ? size : width, drawHeight = size ? size : height;
    int stepX = (width << 16) / drawWidth, stepY = (height << 16) / drawHeight;
    x += offset;
    for (int row = 0; row < drawHeight; row++)
    {
        if (y + row < clipTop || y + row >= clipBottom)
            continue;
        const u16 *in = pixels + (row * stepY >> 16) * width;
        u16 *out = target + (y + row) * SCREEN_WIDTH;
        for (int column = 0; column < drawWidth; column++)
        {
            u16 color = in[column * stepX >> 16];
            if ((color & BIT(15)) && (unsigned)(x + column) < SCREEN_WIDTH)
                out[x + column] = color;
        }
    }
}

void gfxImage(int x, int y, int width, int height, const u16 *pixels)
{
    gfxImageScaled(x, y, 0, width, height, pixels);
}

static unsigned nextCodepoint(const char **text)
{
    const unsigned char *bytes = (const unsigned char *)*text;
    unsigned value = bytes[0];
    int extra = value >= 0xF0 ? 3 : value >= 0xE0 ? 2 : value >= 0xC0 ? 1 : 0;
    if (extra)
        value &= 0x3F >> extra;
    int used = 1;
    while (used <= extra && (bytes[used] & 0xC0) == 0x80)
        value = value << 6 | (bytes[used++] & 0x3F);
    *text += used;
    return value < 32 || value > 255 ? '?' : value;
}

static void glyph(int x, int y, unsigned codepoint, u16 color)
{
    x += offset;
    if (x < 0 || x > SCREEN_WIDTH - 10)
        return;
    y -= 1;
    for (int row = 0; row < 13; row++)
    {
        if (y + row < clipTop || y + row >= clipBottom)
            continue;
        u16 *out = target + (y + row) * SCREEN_WIDTH + x;
        for (unsigned bits = fontData[codepoint - 32][row]; bits; bits >>= 1, out++)
            if (bits & 1)
                *out = color;
    }
}

int gfxTextWidth(const char *text)
{
    int width = 0;
    while (*text)
        width += fontWidth[nextCodepoint(&text) - 32];
    return width;
}

void gfxText(int x, int y, const char *text, u16 color, int maxWidth)
{
    for (int used = 0; *text;)
    {
        unsigned codepoint = nextCodepoint(&text);
        used += fontWidth[codepoint - 32];
        if (used > maxWidth)
            return;
        glyph(x + used - fontWidth[codepoint - 32], y, codepoint, color);
    }
}

void gfxBold(int x, int y, const char *text, u16 color, int maxWidth)
{
    gfxText(x, y, text, color, maxWidth);
    gfxText(x + 1, y, text, color, maxWidth);
}

static const char *lineEnd(const char *text, int width)
{
    const char *cursor = text, *space = NULL;
    for (int used = 0; *cursor;)
    {
        const char *start = cursor;
        unsigned codepoint = nextCodepoint(&cursor);
        used += fontWidth[codepoint - 32];
        if (codepoint == ' ')
            space = start;
        if (used > width && start != text)
            return space ? space : start;
    }
    return cursor;
}

int gfxScroll(int x, int y, const char *text, u16 color, int width, int first, int count)
{
    int line = 0;
    for (; *text; line++)
    {
        const char *end = lineEnd(text, width);
        const char *rest = end;
        while (*rest == ' ')
            rest++;
        if (line >= first && line < first + count)
        {
            bool cut = line == first + count - 1 && *rest;
            if (cut)
                end = lineEnd(text, width - 12);
            int column = x, row = y + (line - first) * 11;
            while (text < end)
            {
                unsigned codepoint = nextCodepoint(&text);
                glyph(column, row, codepoint, color);
                column += fontWidth[codepoint - 32];
            }
            if (cut)
                gfxText(column, row, "...", color, 12);
        }
        text = rest;
    }
    return line;
}

int gfxWrap(int x, int y, const char *text, u16 color, int width, int maxLines)
{
    int lines = gfxScroll(x, y, text, color, width, 0, maxLines);
    return lines < maxLines ? lines : maxLines;
}

void gfxLogo(int x, int y, unsigned frame)
{
    static const u8 letters[6][9] = {
        { 30, 51, 3, 3, 59, 51, 51, 62, 0 }, { 51, 51, 55, 63, 59, 51, 51, 51, 0 }, { 30, 51, 3, 30, 48, 48, 51, 30, 0 },
        { 3, 3, 31, 51, 51, 51, 51, 51, 0 }, { 0, 0, 30, 51, 51, 51, 51, 30, 0 }, { 0, 0, 31, 51, 51, 31, 3, 3, 3 } };
    int shine = frame % 240;
    for (int i = 0; i < 6; i++)
        for (int row = 0; row < 9; row++)
            for (int column = 0; column < 6; column++)
                if (letters[i][row] >> column & 1)
                {
                    int at = i * 7 + column;
                    u16 color = at + row / 2 >= shine && at + row / 2 < shine + 4 ? COLOR(255, 236, 140) : COLOR(255, 255, 255);
                    gfxRect(x + at, y + row, 2, 1, color);
                }
    gfxRect(x, y + 10, 42, 1, COLOR(255, 255, 255));
}

void gfxPresent(int screens)
{
    for (int screen = 0; screen < 2; screen++)
        if (screens & BIT(screen))
            DC_FlushRange(buffers[screen], sizeof(buffers[screen]));
    swiWaitForVBlank();
    for (int screen = 0; screen < 2; screen++)
        if (screens & BIT(screen))
            dmaCopyWords(3, buffers[screen], bgGetGfxPtr(backgrounds[screen]), sizeof(buffers[screen]));
}

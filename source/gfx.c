#include <string.h>

#include "font_data.h"
#include "gfx.h"

#define PIXELS (SCREEN_WIDTH * SCREEN_HEIGHT)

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

void gfxRect(int x, int y, int width, int height, u16 color)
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

const ThemePalette *theme = &light;

void gfxTheme(bool useDark)
{
    theme = useDark ? &dark : &light;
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

void gfxBackground(unsigned frame)
{
    for (int row = 0; row < SCREEN_HEIGHT; row += 4)
        gfxRect(-offset, row, SCREEN_WIDTH, 4, mix(theme->top, theme->bottom, row, SCREEN_HEIGHT));
    int drift = frame / 6 % 32;
    for (int y = drift - 32; y < SCREEN_HEIGHT; y += 32)
        for (int x = drift - 32; x < SCREEN_WIDTH; x += 32)
        {
            gfxRect(x - offset + 1, y, 1, 3, theme->pattern);
            gfxRect(x - offset, y + 1, 3, 1, theme->pattern);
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
    int top = y + (pressed ? 2 : 0);
    gfxRound(x, y + 3, width, height - 3, shade);
    gfxRound(x, top, width, height - 3, color);
    gfxRect(x + 4, top + 1, width - 8, 1, mix(color, 0xFFFF, 1, 3));
}

void gfxImage(int x, int y, int width, int height, const u16 *pixels)
{
    for (int row = 0; row < height; row++)
        for (int column = 0; column < width; column++)
        {
            u16 color = pixels[row * width + column];
            if (color & BIT(15))
                gfxRect(x + column, y + row, 1, 1, color);
        }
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

int gfxTextWidth(const char *text)
{
    int width = 0;
    while (*text)
    {
        nextCodepoint(&text);
        width += 6;
    }
    return width;
}

static void glyph(int x, int y, unsigned codepoint, u16 color)
{
    for (int row = 0; row < 10; row++)
        for (int column = 0; column < 6; column++)
            if (fontData[codepoint - 32][row] >> column & 1)
                gfxRect(x + column, y + row, 1, 1, color);
}

void gfxText(int x, int y, const char *text, u16 color, int maxWidth)
{
    for (int used = 6; *text && used <= maxWidth; used += 6, x += 6)
        glyph(x, y, nextCodepoint(&text), color);
}

void gfxBold(int x, int y, const char *text, u16 color, int maxWidth)
{
    gfxText(x, y, text, color, maxWidth);
    gfxText(x + 1, y, text, color, maxWidth);
}

int gfxWrap(int x, int y, const char *text, u16 color, int width, int maxLines)
{
    int perLine = width / 6;
    int line = 0;
    while (*text && line < maxLines)
    {
        const char *cursor = text;
        const char *end = text;
        const char *space = NULL;
        for (int count = 0; *cursor && count < perLine; count++)
        {
            if (nextCodepoint(&cursor) == ' ')
                space = end;
            end = cursor;
        }
        if (*cursor && *cursor != ' ' && space)
            end = space;
        const char *rest = end;
        while (*rest == ' ')
            rest++;
        bool cut = line == maxLines - 1 && *rest;
        if (cut)
        {
            const char *scan = text, *limit = text, *word = NULL;
            for (int count = 0; scan < end && count <= perLine - 3; count++)
            {
                if (*scan == ' ')
                    word = scan;
                limit = scan;
                nextCodepoint(&scan);
            }
            if (scan < end)
                end = word ? word : limit;
        }
        int column = x;
        for (; text < end; column += 6)
            glyph(column, y + line * 11, nextCodepoint(&text), color);
        if (cut)
            gfxText(column, y + line * 11, "...", color, 18);
        while (*text == ' ')
            text++;
        line++;
    }
    return line;
}

void gfxPresent(void)
{
    DC_FlushRange(buffers, sizeof(buffers));
    swiWaitForVBlank();
    for (int screen = 0; screen < 2; screen++)
        dmaCopy(buffers[screen], bgGetGfxPtr(backgrounds[screen]), sizeof(buffers[screen]));
}

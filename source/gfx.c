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

void gfxCard(int x, int y, int width, int height, u16 color)
{
    gfxRound(x + 1, y + 2, width, height, SHADOW);
    gfxRound(x, y, width, height, color);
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
        for (int column = x; text < end; column += 6)
            glyph(column, y + line * 11, nextCodepoint(&text), color);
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

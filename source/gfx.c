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

void gfxRect(int x, int y, int width, int height, u16 color)
{
    for (int row = y < 0 ? 0 : y; row < y + height && row < SCREEN_HEIGHT; row++)
        for (int column = x < 0 ? 0 : x; column < x + width && column < SCREEN_WIDTH; column++)
            target[row * SCREEN_WIDTH + column] = color;
}

static void rounded(int x, int y, int width, int height, u16 color)
{
    gfxRect(x + 2, y, width - 4, height, color);
    gfxRect(x + 1, y + 1, width - 2, height - 2, color);
    gfxRect(x, y + 2, width, height - 4, color);
}

void gfxCard(int x, int y, int width, int height, u16 color)
{
    rounded(x + 2, y + 2, width, height, SHADOW);
    rounded(x, y, width, height, color);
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
    cothread_yield_irq(IRQ_VBLANK);
    for (int screen = 0; screen < 2; screen++)
        dmaCopy(buffers[screen], bgGetGfxPtr(backgrounds[screen]), sizeof(buffers[screen]));
}

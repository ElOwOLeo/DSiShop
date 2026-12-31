#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "i18n.h"
#include "keyboard.h"

#define CAPACITY 160
#define MAX_KEYS 64
#define VISIBLE_WIDTH 232

typedef enum { KEY_INSERT, KEY_SHIFT_CASE, KEY_SPACE_CHAR, KEY_BACK, KEY_WIPE, KEY_DONE, KEY_ABORT } KeyKind;

typedef struct {
    u8 x, y, width;
    KeyKind kind;
    char text[12];
} Key;

static Key keys[MAX_KEYS];
static int keyCount, cursor, limit, pressed, pressedFrames;
static char buffer[CAPACITY];
static const char *heading;
static KeyboardMode mode;
static bool shift;

static void addKey(int x, int y, int width, KeyKind kind, const char *text)
{
    Key *key = &keys[keyCount++];
    key->x = x;
    key->y = y;
    key->width = width;
    key->kind = kind;
    snprintf(key->text, sizeof(key->text), "%s", text);
}

static void addRow(int x, int y, const char *letters)
{
    for (int i = 0; letters[i]; i++)
    {
        char text[2] = { letters[i], '\0' };
        if (shift && text[0] >= 'a' && text[0] <= 'z')
            text[0] -= 'a' - 'A';
        addKey(x + i * 25, y, 23, KEY_INSERT, text);
    }
}

static void layout(void)
{
    keyCount = 0;
    if (mode == KEYBOARD_URL)
    {
        addKey(3, 36, 76, KEY_INSERT, "https://");
        addKey(81, 36, 70, KEY_INSERT, "http://");
        addKey(153, 36, 100, KEY_INSERT, ".github.io/");
        static const char *const symbols[] = { "/", ".", ":", "-", "_", "?", "&", "=" };
        for (int i = 0; i < 8; i++)
            addKey(3 + i * 31, 54, 29, KEY_INSERT, symbols[i]);
    }
    else
        addRow(28, 54, ".,-_!?'&");
    addRow(3, 74, "1234567890");
    addRow(3, 94, "qwertyuiop");
    addRow(15, 114, "asdfghjkl");
    addRow(40, 134, "zxcvbnm");
    addKey(3, 154, 56, KEY_SHIFT_CASE, tr(STR_SHIFT));
    addKey(61, 154, 70, KEY_SPACE_CHAR, mode == KEYBOARD_URL ? "-" : tr(STR_SPACE));
    addKey(133, 154, 58, KEY_BACK, tr(STR_DELETE));
    addKey(193, 154, 60, KEY_WIPE, tr(STR_WIPE));
    addKey(3, 174, 123, KEY_ABORT, tr(STR_CANCEL));
    addKey(130, 174, 123, KEY_DONE, tr(STR_ACCEPT));
}

void keyboardOpen(const char *title, const char *initial, KeyboardMode next, int maximum)
{
    heading = title;
    mode = next;
    limit = maximum < CAPACITY ? maximum : CAPACITY - 1;
    snprintf(buffer, limit + 1, "%s", initial);
    cursor = strlen(buffer);
    shift = false;
    pressedFrames = 0;
    layout();
}

const char *keyboardText(void)
{
    return buffer;
}

static void insert(const char *text)
{
    int length = strlen(buffer), extra = strlen(text);
    if (length + extra > limit)
        return;
    memmove(buffer + cursor + extra, buffer + cursor, length - cursor + 1);
    memcpy(buffer + cursor, text, extra);
    cursor += extra;
}

static void erase(void)
{
    if (!cursor)
        return;
    memmove(buffer + cursor - 1, buffer + cursor, strlen(buffer) - cursor + 1);
    cursor--;
}

static KeyboardResult press(const Key *key)
{
    switch (key->kind)
    {
        case KEY_INSERT:
            insert(key->text);
            break;
        case KEY_SHIFT_CASE:
            shift = !shift;
            layout();
            break;
        case KEY_SPACE_CHAR:
            insert(mode == KEYBOARD_URL ? "-" : " ");
            break;
        case KEY_BACK:
            erase();
            break;
        case KEY_WIPE:
            buffer[0] = '\0';
            cursor = 0;
            break;
        case KEY_DONE:
            return KEYBOARD_ACCEPTED;
        case KEY_ABORT:
            return KEYBOARD_CANCELLED;
    }
    return KEYBOARD_EDITING;
}

KeyboardResult keyboardInput(u32 down, u32 repeat)
{
    if (down & KEY_START)
        return KEYBOARD_ACCEPTED;
    if (down & KEY_SELECT)
        return KEYBOARD_CANCELLED;
    if (down & KEY_R)
    {
        shift = !shift;
        layout();
    }
    if (repeat & KEY_B)
        erase();
    if ((repeat & KEY_LEFT) && cursor)
        cursor--;
    if ((repeat & KEY_RIGHT) && buffer[cursor])
        cursor++;
    if (!(down & KEY_TOUCH))
        return KEYBOARD_EDITING;
    touchPosition point;
    touchRead(&point);
    for (int i = 0; i < keyCount; i++)
        if (point.px >= keys[i].x && point.px < keys[i].x + keys[i].width && point.py >= keys[i].y && point.py < keys[i].y + 18)
        {
            pressed = i;
            pressedFrames = 5;
            return press(&keys[i]);
        }
    return KEYBOARD_EDITING;
}

static void drawField(void)
{
    char before[CAPACITY];
    int start = 0;
    snprintf(before, sizeof(before), "%.*s", cursor, buffer);
    while (gfxTextWidth(before + start) > VISIBLE_WIDTH - 8)
        start++;
    gfxCard(6, 15, 242, 17, CARD);
    gfxText(12, 19, buffer + start, INK, VISIBLE_WIDTH);
    gfxRect(12 + gfxTextWidth(before + start), 18, 1, 11, BLUE);
}

void keyboardDraw(void)
{
    gfxBold(8, 2, heading, INK, 240);
    drawField();
    for (int i = 0; i < keyCount; i++)
    {
        const Key *key = &keys[i];
        bool lit = pressedFrames > 0 && i == pressed;
        u16 color = key->kind == KEY_DONE ? GREEN : key->kind == KEY_ABORT ? CORAL : key->kind == KEY_INSERT ? CARD : GRAY;
        if (lit || (key->kind == KEY_SHIFT_CASE && shift))
            color = BLUE;
        gfxRound(key->x, key->y + 1, key->width, 18, SHADOW);
        gfxRound(key->x, key->y, key->width, 17, color);
        gfxText(key->x + (key->width - gfxTextWidth(key->text)) / 2, key->y + 4, key->text, key->kind == KEY_INSERT && !lit ? INK : WHITE, key->width);
    }
    if (pressedFrames > 0)
        pressedFrames--;
}

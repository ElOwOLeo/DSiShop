#pragma once
#include <nds.h>
#include <stdbool.h>

typedef enum { KEYBOARD_TEXT, KEYBOARD_URL } KeyboardMode;
typedef enum { KEYBOARD_EDITING, KEYBOARD_ACCEPTED, KEYBOARD_CANCELLED } KeyboardResult;

void keyboardOpen(const char *title, const char *initial, KeyboardMode mode, int limit);
KeyboardResult keyboardInput(u32 down, u32 repeat);
void keyboardDraw(void);
const char *keyboardText(void);

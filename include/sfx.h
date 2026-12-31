#pragma once
#include <stdbool.h>

typedef enum { SFX_MOVE, SFX_CONFIRM, SFX_BACK, SFX_TRANSITION, SFX_DONE, SFX_ERROR, SFX_CHIME, SFX_COUNT } Sfx;

void sfxInit(void);
void sfxPlay(Sfx effect, bool enabled);
void sfxShutdown(void);

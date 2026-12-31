#pragma once
#include <stdbool.h>

typedef enum { SFX_MOVE, SFX_CONFIRM, SFX_BACK, SFX_TRANSITION, SFX_DONE, SFX_ERROR, SFX_CHIME, SFX_FANFARE, SFX_COUNT } Sfx;

void sfxInit(void);
void sfxPlay(Sfx effect, int level);
void sfxMusic(int level);
void sfxNote(int index, int level);
void sfxUpdate(void);
void sfxShutdown(void);

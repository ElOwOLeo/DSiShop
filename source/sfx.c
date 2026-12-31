#include <stdlib.h>

#include <nds.h>

#include "net.h"
#include "sfx.h"

#define RATE 16384
#define NOTE 1300
#define MUSIC_RATE 11025
#define BEAT (MUSIC_RATE * 2 / 5)
#define LOOP (BEAT * 16)

static s16 samples[SFX_COUNT][NOTE * 3] __attribute__((aligned(32)));
static s8 music[LOOP] __attribute__((aligned(32)));
static int lengths[SFX_COUNT];
static int voice = -1, song = -1, duck;
static u32 lastMove;

static void note(Sfx effect, int frequency, int length, int volume)
{
    s16 *out = samples[effect] + lengths[effect];
    int attack = length / 16;
    u32 phase = 0;
    for (int i = 0; i < length; i++)
    {
        int decay = (length - i) * 256 / length;
        int envelope = i < attack ? i * 256 / attack : decay * decay / 256;
        int harmonic = abs((int)(phase * 2 & 32767) - 16384) - 8192;
        int value = (sinLerp(phase & 32767) * volume >> 12) + harmonic * volume / 40000;
        value = value * envelope >> 8;
        if (abs(value) > 24000)
            value = (value > 0 ? 1 : -1) * (24000 + (abs(value) - 24000) / 4);
        out[i] = value;
        phase += frequency * 32768 / RATE;
    }
    lengths[effect] += length;
}

static void chime(int start, int frequency, int volume)
{
    u32 phase = 0;
    int length = BEAT * 2;
    for (int i = 0; i < length; i++)
    {
        int decay = (length - i) * 256 / length;
        int envelope = i < 200 ? i * 256 / 200 : decay * decay / 256;
        int at = (start + i) % LOOP;
        int value = music[at] + ((sinLerp(phase & 32767) * volume >> 12) * envelope >> 8);
        music[at] = value > 127 ? 127 : value < -127 ? -127 : value;
        phase += frequency * 32768 / MUSIC_RATE;
    }
}

static void compose(void)
{
    static const u16 chords[4][4] = {
        { 523, 659, 784, 988 }, { 440, 523, 659, 784 }, { 349, 440, 523, 659 }, { 392, 494, 587, 784 } };
    for (int beat = 0; beat < 16; beat++)
    {
        int frequency = chords[beat / 4][beat % 4];
        chime(beat * BEAT, frequency, 48);
        chime(beat * BEAT + BEAT * 3 / 4, frequency, 16);
        if (beat % 4 == 0)
            chime(beat * BEAT, chords[beat / 4][0] / 2, 30);
    }
}

void sfxInit(void)
{
    soundEnable();
    if (lengths[SFX_MOVE])
        return;
    note(SFX_MOVE, 740, 600, 16000);
    note(SFX_CONFIRM, 660, 700, 26000);
    note(SFX_CONFIRM, 990, 1100, 26000);
    note(SFX_BACK, 880, 700, 24000);
    note(SFX_BACK, 587, 1100, 24000);
    note(SFX_TRANSITION, 620, 1200, 14000);
    note(SFX_DONE, 784, NOTE, 26000);
    note(SFX_DONE, 988, NOTE, 26000);
    note(SFX_DONE, 1175, NOTE, 26000);
    note(SFX_ERROR, 520, NOTE, 26000);
    note(SFX_ERROR, 390, NOTE, 26000);
    note(SFX_CHIME, 1568, NOTE, 20000);
    note(SFX_CHIME, 2093, NOTE * 2, 20000);
    compose();
    DC_FlushRange(samples, sizeof(samples));
    DC_FlushRange(music, sizeof(music));
}

void sfxMusic(bool enabled)
{
    if (enabled && song < 0)
        song = soundPlaySample(music, SoundFormat_8Bit, LOOP, MUSIC_RATE, 60, 64, true, 0);
    else if (!enabled && song >= 0)
    {
        soundKill(song);
        song = -1;
    }
}

void sfxUpdate(void)
{
    if (duck > 0 && --duck == 0 && song >= 0)
        soundSetVolume(song, 60);
}

void sfxPlay(Sfx effect, int level)
{
    if (!level || (effect == SFX_MOVE && frameCount - lastMove < 4))
        return;
    if (effect == SFX_MOVE)
        lastMove = frameCount;
    if (song >= 0)
    {
        soundSetVolume(song, 24);
        duck = 18;
    }
    voice = soundPlaySample(samples[effect], SoundFormat_16Bit, lengths[effect] * 2, RATE, level > 1 ? 127 : 64, 64, false, 0);
}

void sfxShutdown(void)
{
    sfxMusic(false);
    if (voice >= 0)
        soundKill(voice);
    voice = -1;
    soundDisable();
}

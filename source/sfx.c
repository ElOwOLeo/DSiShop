#include <stdlib.h>

#include <nds.h>

#include "net.h"
#include "sfx.h"

#define RATE 16384
#define NOTE 1300
#define MUSIC_RATE 11025
#define BEAT (MUSIC_RATE * 2 / 5)
#define LOOP (BEAT * 16)

static s16 samples[SFX_FANFARE][NOTE * 3] __attribute__((aligned(32)));
static s16 fanfare[NOTE * 8] __attribute__((aligned(32)));
static s16 music[LOOP] __attribute__((aligned(32)));
static int lengths[SFX_COUNT];
static int voice = -1, song = -1, duck;
static u32 lastMove;

static int saturate(int value)
{
    int level = abs(value);
    if (level > 24000)
        level = 24000 + (level - 24000) / 4;
    if (level > 32000)
        level = 32000;
    return value < 0 ? -level : level;
}

static s16 *bufferFor(Sfx effect)
{
    return effect == SFX_FANFARE ? fanfare : samples[effect];
}

static void note(Sfx effect, int frequency, int length, int volume)
{
    s16 *out = bufferFor(effect) + lengths[effect];
    int attack = length / 16;
    u32 phase = 0;
    for (int i = 0; i < length; i++)
    {
        int envelope = i < attack ? i * 256 / attack : i < length / 2 ? 256 : (length - i) * 512 / length;
        int value = (sinLerp(phase & 32767) * volume >> 12) + (sinLerp(phase * 3 & 32767) * volume >> 14);
        value = value * envelope >> 8;
        value = saturate(value);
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
        music[at] = saturate(value);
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
        chime(beat * BEAT, frequency, 17000);
        chime(beat * BEAT + BEAT * 3 / 4, frequency, 6000);
        if (beat % 4 == 0)
            chime(beat * BEAT, chords[beat / 4][0] / 2, 9000);
    }
}

void sfxInit(void)
{
    soundEnable();
    if (lengths[SFX_MOVE])
        return;
    note(SFX_MOVE, 1500, 600, 30000);
    note(SFX_CONFIRM, 1320, 700, 30000);
    note(SFX_CONFIRM, 1976, 1100, 30000);
    note(SFX_BACK, 1568, 700, 30000);
    note(SFX_BACK, 1175, 1100, 30000);
    note(SFX_TRANSITION, 1047, 1200, 30000);
    note(SFX_DONE, 1568, NOTE, 30000);
    note(SFX_DONE, 1976, NOTE, 30000);
    note(SFX_DONE, 2349, NOTE, 30000);
    note(SFX_ERROR, 1040, NOTE, 30000);
    note(SFX_ERROR, 830, NOTE, 30000);
    note(SFX_CHIME, 2093, NOTE, 30000);
    note(SFX_CHIME, 2637, NOTE * 2, 30000);
    note(SFX_FANFARE, 1047, NOTE, 30000);
    note(SFX_FANFARE, 1319, NOTE, 30000);
    note(SFX_FANFARE, 1568, NOTE, 30000);
    note(SFX_FANFARE, 2093, NOTE * 5, 30000);
    compose();
    DC_FlushRange(samples, sizeof(samples));
    DC_FlushRange(fanfare, sizeof(fanfare));
    DC_FlushRange(music, sizeof(music));
}

static const u8 musicLevels[4] = { 0, 45, 80, 120 };
static const u8 effectLevels[4] = { 0, 64, 96, 127 };
static int musicVolume;

void sfxMusic(int level)
{
    soundSetMixerVolume(127);
    musicVolume = musicLevels[level & 3];
    if (level && song < 0)
        song = soundPlaySample(music, SoundFormat_16Bit, sizeof(music), MUSIC_RATE, musicVolume, 64, true, 0);
    else if (level)
        soundSetVolume(song, musicVolume);
    else if (song >= 0)
    {
        soundKill(song);
        song = -1;
    }
}

void sfxUpdate(void)
{
    if (duck > 0 && --duck == 0 && song >= 0)
        soundSetVolume(song, musicVolume);
}

static void quiet(void)
{
    if (song >= 0)
    {
        soundSetVolume(song, musicVolume / 2);
        duck = 12;
    }
}

void sfxPlay(Sfx effect, int level)
{
    if (!level || (effect == SFX_MOVE && frameCount - lastMove < 4))
        return;
    if (effect == SFX_MOVE)
        lastMove = frameCount;
    quiet();
    if (effect == SFX_FANFARE)
        duck *= 2;
    voice = soundPlaySample(bufferFor(effect), SoundFormat_16Bit, lengths[effect] * 2, RATE, effectLevels[level & 3], 64, false, 0);
}

void sfxNote(int index, int level)
{
    static const u16 pentatonic[5] = { 256, 288, 323, 384, 430 };
    if (!level)
        return;
    quiet();
    voice = soundPlaySample(samples[SFX_CONFIRM], SoundFormat_16Bit, lengths[SFX_CONFIRM] * 2, RATE * pentatonic[index % 5] / 384, effectLevels[level & 3], 64, false, 0);
}

void sfxShutdown(void)
{
    sfxMusic(0);
    if (voice >= 0)
        soundKill(voice);
    voice = -1;
    soundDisable();
}

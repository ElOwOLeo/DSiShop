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
static s16 tracks[TRACK_COUNT][LOOP] __attribute__((aligned(32)));
static bool composed[TRACK_COUNT];
static Track wanted, playing;
static int fade = 8, musicLevel;
static bool muted;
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

static void chime(s16 *music, int start, int frequency, int volume)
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

static void compose(Track track)
{
    static const u16 chords[TRACK_COUNT][4][4] = {
        { { 523, 659, 784, 988 }, { 440, 523, 659, 784 }, { 349, 440, 523, 659 }, { 392, 494, 587, 784 } },
        { { 220, 330, 440, 523 }, { 175, 262, 349, 440 }, { 147, 220, 294, 349 }, { 165, 247, 330, 415 } },
        { { 523, 784, 659, 1047 }, { 392, 587, 494, 784 }, { 440, 659, 523, 880 }, { 349, 523, 440, 698 } } };
    s16 *music = tracks[track];
    for (int beat = 0; beat < 16; beat++)
    {
        const u16 *chord = chords[track][beat / 4];
        if (track == TRACK_NIGHT)
        {
            if (beat % 2 == 0)
                chime(music, beat * BEAT, chord[beat % 4 + 1], 9000);
            if (beat % 4 == 0)
                chime(music, beat * BEAT, chord[0], 8000);
        }
        else if (track == TRACK_STORE)
        {
            chime(music, beat * BEAT, chord[beat % 4], 13000);
            chime(music, beat * BEAT + BEAT / 2, chord[(beat + 2) % 4], 9000);
            if (beat % 2 == 0)
                chime(music, beat * BEAT, chord[0] / 2, 9000);
        }
        else
        {
            chime(music, beat * BEAT, chord[beat % 4], 17000);
            chime(music, beat * BEAT + BEAT * 3 / 4, chord[beat % 4], 6000);
            if (beat % 4 == 0)
                chime(music, beat * BEAT, chord[0] / 2, 9000);
        }
    }
    DC_FlushRange(music, sizeof(tracks[0]));
    composed[track] = true;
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
    DC_FlushRange(samples, sizeof(samples));
    DC_FlushRange(fanfare, sizeof(fanfare));
}

static const u8 musicLevels[4] = { 0, 45, 80, 120 };
static const u8 effectLevels[4] = { 0, 64, 96, 127 };
static int musicVolume;

static int targetVolume(void)
{
    return musicVolume * fade / 8 / (duck > 0 ? 2 : 1);
}

static void startSong(void)
{
    playing = wanted;
    if (!composed[playing])
        compose(playing);
    song = soundPlaySample(tracks[playing], SoundFormat_16Bit, sizeof(tracks[0]), MUSIC_RATE, targetVolume(), 64, true, 0);
}

static void stopSong(void)
{
    if (song >= 0)
        soundKill(song);
    song = -1;
}

void sfxMusic(int level)
{
    soundSetMixerVolume(127);
    musicLevel = level & 3;
    musicVolume = musicLevels[musicLevel];
    if (!musicLevel || muted)
        stopSong();
    else if (song < 0)
    {
        fade = 0;
        startSong();
    }
    else
        soundSetVolume(song, targetVolume());
}

void sfxScene(Track track)
{
    wanted = track;
}

void sfxMute(bool mute)
{
    muted = mute;
}

bool sfxAudible(void)
{
    return song >= 0;
}

void sfxUpdate(void)
{
    if (duck > 0)
        duck--;
    if (song < 0)
        return;
    if (wanted != playing)
    {
        if (fade > 0)
            fade--;
        if (!fade)
        {
            stopSong();
            startSong();
            return;
        }
    }
    else if (fade < 8)
        fade++;
    soundSetVolume(song, targetVolume());
}

static void quiet(void)
{
    if (song >= 0)
    {
        duck = 12;
        soundSetVolume(song, targetVolume());
    }
}

void sfxPlay(Sfx effect, int level)
{
    if (!level || muted || (effect == SFX_MOVE && frameCount - lastMove < 4))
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
    if (!level || muted)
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

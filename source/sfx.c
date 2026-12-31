#include <nds.h>

#include "net.h"
#include "sfx.h"

#define RATE 16384
#define NOTE 1300

static s16 samples[SFX_COUNT][NOTE * 3] __attribute__((aligned(32)));
static int lengths[SFX_COUNT];
static int voice = -1;
static u32 lastMove;

static void note(Sfx effect, int frequency, int length, int volume)
{
    s16 *out = samples[effect] + lengths[effect];
    int attack = length / 8;
    u32 phase = 0;
    for (int i = 0; i < length; i++)
    {
        int decay = (length - i) * 256 / length;
        int envelope = i < attack ? i * 256 / attack : decay * decay / 256;
        out[i] = (sinLerp(phase & 32767) * volume >> 12) * envelope >> 8;
        phase += frequency * 32768 / RATE;
    }
    lengths[effect] += length;
}

void sfxInit(void)
{
    soundEnable();
    if (lengths[SFX_MOVE])
        return;
    note(SFX_MOVE, 620, 500, 5000);
    note(SFX_CONFIRM, 660, 700, 8000);
    note(SFX_CONFIRM, 990, 1100, 8000);
    note(SFX_BACK, 660, 700, 7000);
    note(SFX_BACK, 440, 1100, 7000);
    note(SFX_TRANSITION, 520, 1200, 4000);
    note(SFX_DONE, 523, NOTE, 8000);
    note(SFX_DONE, 659, NOTE, 8000);
    note(SFX_DONE, 784, NOTE, 8000);
    note(SFX_ERROR, 280, NOTE, 8000);
    note(SFX_ERROR, 210, NOTE, 8000);
    note(SFX_CHIME, 1568, NOTE, 6000);
    note(SFX_CHIME, 2093, NOTE * 2, 6000);
    DC_FlushRange(samples, sizeof(samples));
}

void sfxPlay(Sfx effect, bool enabled)
{
    if (!enabled || (effect == SFX_MOVE && frameCount - lastMove < 4))
        return;
    if (effect == SFX_MOVE)
        lastMove = frameCount;
    voice = soundPlaySample(samples[effect], SoundFormat_16Bit, lengths[effect] * 2, RATE, 90, 64, false, 0);
}

void sfxShutdown(void)
{
    if (voice >= 0)
        soundKill(voice);
    voice = -1;
    soundDisable();
}

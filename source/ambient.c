#include <time.h>

#include "ambient.h"
#include "net.h"

#define REFRESH_FRAMES (60 * 30)

static Ambient now = { 720, 6, 15, PHASE_DAY, false };
static unsigned checked;

static Phase phaseFor(int hour)
{
    if (hour >= 5 && hour < 8)
        return PHASE_DAWN;
    if (hour >= 8 && hour < 17)
        return PHASE_DAY;
    if (hour >= 17 && hour < 20)
        return PHASE_SUNSET;
    return PHASE_NIGHT;
}

bool ambientUpdate(bool force)
{
    if (!force && frameCount - checked < REFRESH_FRAMES)
        return false;
    checked = frameCount;
    time_t seconds = time(NULL);
    const struct tm *clock = localtime(&seconds);
    if (!clock)
        return false;
    Ambient next = { clock->tm_hour % 24 * 60 + clock->tm_min, clock->tm_mon + 1, clock->tm_mday, PHASE_DAY, false };
    next.phase = phaseFor(next.minutes / 60);
    next.night = next.minutes < 7 * 60 || next.minutes >= 19 * 60;
    bool changed = force || next.phase != now.phase || next.night != now.night || next.day != now.day || next.minutes / 30 != now.minutes / 30;
    now = next;
    return changed;
}

const Ambient *ambientNow(void)
{
    return &now;
}

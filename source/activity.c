#include "activity.h"
#include "net.h"

#define PULSE_FRAMES 12

static unsigned last;
static bool used;

void activityPulse(void)
{
    last = frameCount;
    used = true;
}

bool activityActive(void)
{
    return used && frameCount - last < PULSE_FRAMES;
}

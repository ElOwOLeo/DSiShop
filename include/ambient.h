#pragma once
#include <stdbool.h>

typedef enum { PHASE_DAWN, PHASE_DAY, PHASE_SUNSET, PHASE_NIGHT } Phase;

typedef struct {
    int minutes;
    int month;
    int day;
    Phase phase;
    bool night;
} Ambient;

bool ambientUpdate(bool force);
const Ambient *ambientNow(void);

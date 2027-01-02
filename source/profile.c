#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include "config.h"
#include "maint.h"
#include "profile.h"
#include "activity.h"

#define PROFILE_PATH STORE_DIR "/profile.txt"
#define SESSION_PATH STORE_DIR "/session.txt"
#define MAX_HISTORY 128
#define SESSION_LIMIT (12 * 60 * 60)

typedef struct {
    char file[64];
    uint32_t opens;
    uint32_t seconds;
} History;

static History history[MAX_HISTORY];
static int historyCount, stars;
static char name[PROFILE_NAME_SIZE] = "leo";
static unsigned unlocked, toasts;
static bool dirty;
static unsigned birthMonth, birthDay;

static History *entryFor(const char *file)
{
    for (int i = 0; i < historyCount; i++)
        if (!strcasecmp(history[i].file, file))
            return &history[i];
    History *entry = &history[historyCount < MAX_HISTORY ? historyCount++ : MAX_HISTORY - 1];
    *entry = (History){ "", 0, 0 };
    snprintf(entry->file, sizeof(entry->file), "%.63s", file);
    return entry;
}

void profileLoad(void)
{
    char line[160];
    FILE *file = fopen(PROFILE_PATH, "r");
    while (file && fgets(line, sizeof(line), file))
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (!strncmp(line, "name=", 5) && line[5])
            snprintf(name, sizeof(name), "%.15s", line + 5);
        else if (!strncmp(line, "birthday=", 9))
            sscanf(line + 9, "%u/%u", &birthDay, &birthMonth);
        else if (!strncmp(line, "stars=", 6))
            stars = atoi(line + 6);
        else if (!strncmp(line, "unlocked=", 9))
            unlocked = strtoul(line + 9, NULL, 10);
        else if (!strncmp(line, "play=", 5))
        {
            char *next;
            uint32_t opens = strtoul(line + 5, &next, 10);
            if (*next != '|')
                continue;
            uint32_t seconds = strtoul(next + 1, &next, 10);
            if (*next != '|' || !next[1])
                continue;
            History *entry = entryFor(next + 1);
            entry->opens = opens;
            entry->seconds = seconds;
        }
    }
    if (file)
        fclose(file);
}

static bool save(void)
{
    activityPulse();
    FILE *file = fopen(PROFILE_PATH ".tmp", "w");
    if (!file)
        return false;
    bool ok = fprintf(file, "name=%s\nstars=%d\nunlocked=%u\nbirthday=%u/%u\n", name, stars, unlocked, birthDay, birthMonth) > 0;
    for (int i = 0; i < historyCount; i++)
        ok = fprintf(file, "play=%lu|%lu|%s\n", (unsigned long)history[i].opens, (unsigned long)history[i].seconds, history[i].file) > 0 && ok;
    ok = fclose(file) == 0 && ok;
    return ok && fileSwap(PROFILE_PATH ".tmp", PROFILE_PATH);
}

void profileFlush(void)
{
    if (!dirty)
        return;
    dirty = false;
    save();
}

const char *profileName(void)
{
    return name;
}

bool profileRename(const char *next)
{
    if (!next[strspn(next, " ")])
        return false;
    snprintf(name, sizeof(name), "%.15s", next);
    return save();
}

const char *profileBirthday(void)
{
    static char text[24];
    text[0] = '\0';
    if (birthDay && birthMonth)
        snprintf(text, sizeof(text), "%u/%u", birthDay, birthMonth);
    return text;
}

bool profileSetBirthday(const char *text)
{
    unsigned day = 0, month = 0;
    char extra;
    if (text[0] && (sscanf(text, "%u/%u%c", &day, &month, &extra) != 2 || !day || day > 31 || !month || month > 12))
        return false;
    birthDay = day;
    birthMonth = month;
    return save();
}

bool profileBirthdayIs(int month, int day)
{
    return birthMonth == (unsigned)month && birthDay == (unsigned)day;
}

void profileBeginSession(const char *file)
{
    entryFor(file)->opens++;
    save();
    FILE *session = fopen(SESSION_PATH, "w");
    if (!session)
        return;
    fprintf(session, "%lu|%s\n", (unsigned long)time(NULL), file);
    fclose(session);
}

void profileCancelSession(void)
{
    FILE *session = fopen(SESSION_PATH, "r");
    char line[160];
    char *separator = session && fgets(line, sizeof(line), session) ? strchr(line, '|') : NULL;
    if (session)
        fclose(session);
    if (!separator)
        return;
    separator[strcspn(separator, "\r\n")] = '\0';
    History *entry = entryFor(separator + 1);
    if (entry->opens)
        entry->opens--;
    remove(SESSION_PATH);
    save();
}

void profileFinishSession(void)
{
    FILE *session = fopen(SESSION_PATH, "r");
    if (!session)
        return;
    char line[160];
    bool read = fgets(line, sizeof(line), session) != NULL;
    fclose(session);
    remove(SESSION_PATH);
    if (!read)
        return;
    char *next;
    long long started = strtoul(line, &next, 10);
    if (*next != '|')
        return;
    next[strcspn(next, "\r\n")] = '\0';
    long long elapsed = (long long)(unsigned long)time(NULL) - started;
    if (elapsed <= 0 || elapsed > SESSION_LIMIT)
        return;
    entryFor(next + 1)->seconds += elapsed;
    if (profileSeconds() >= 3600)
        profileUnlock(ACH_HOUR);
    dirty = true;
}

uint32_t profileLaunches(void)
{
    uint32_t total = 0;
    for (int i = 0; i < historyCount; i++)
        total += history[i].opens;
    return total;
}

uint32_t profileSeconds(void)
{
    uint32_t total = 0;
    for (int i = 0; i < historyCount; i++)
        total += history[i].seconds;
    return total;
}

int profileStarRecord(void)
{
    return stars;
}

void profileReportStars(int count)
{
    if (count <= stars)
        return;
    stars = count;
    dirty = true;
}

bool profileHas(Achievement achievement)
{
    return unlocked >> achievement & 1;
}

void profileUnlock(Achievement achievement)
{
    if (profileHas(achievement))
        return;
    unlocked |= 1u << achievement;
    toasts |= 1u << achievement;
    dirty = true;
}

bool profileNextToast(Achievement *achievement)
{
    for (int i = 0; i < ACH_COUNT; i++)
        if (toasts >> i & 1)
        {
            toasts &= ~(1u << i);
            *achievement = i;
            return true;
        }
    return false;
}

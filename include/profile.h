#pragma once
#include <stdbool.h>
#include <stdint.h>

#define PROFILE_NAME_SIZE 16

typedef enum { ACH_DOWNLOAD, ACH_SHELF, ACH_COMPLETE, ACH_UPDATE_ALL, ACH_SOURCE, ACH_HOUR, ACH_GIFT, ACH_STARS, ACH_COUNT } Achievement;

void profileLoad(void);
void profileFlush(void);
const char *profileName(void);
bool profileRename(const char *name);
const char *profileBirthday(void);
bool profileSetBirthday(const char *text);
bool profileBirthdayIs(int month, int day);
void profileBeginSession(const char *file);
void profileCancelSession(void);
void profileFinishSession(void);
uint32_t profileLaunches(void);
uint32_t profileSeconds(void);
int profileStarRecord(void);
void profileReportStars(int stars);
bool profileHas(Achievement achievement);
void profileUnlock(Achievement achievement);
bool profileNextToast(Achievement *achievement);

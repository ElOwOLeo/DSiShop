#pragma once
#include <stdbool.h>

#include "config.h"

#define QUEUE_CAPACITY MAX_GAMES

typedef enum { QUEUE_PENDING, QUEUE_DONE, QUEUE_FAILED, QUEUE_SKIPPED } QueueResult;

void queueClear(void);
bool queueAdd(const char *id);
int queueCount(void);
const char *queueId(int index);
void queueSetResult(int index, QueueResult result, int error);
QueueResult queueResult(int index);
int queueError(int index);
int queueTally(QueueResult result);
int queueNextDone(int after);
void queueFinish(void);
bool queueFinished(void);

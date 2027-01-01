#include <stdio.h>
#include <string.h>

#include "queue.h"

typedef struct {
    char id[48];
    unsigned char result;
    unsigned char error;
} QueueItem;

static QueueItem items[QUEUE_CAPACITY];
static int count;
static bool finished;

void queueClear(void)
{
    count = 0;
    finished = false;
}

bool queueAdd(const char *id)
{
    if (finished)
        queueClear();
    for (int i = 0; i < count; i++)
        if (!strcmp(items[i].id, id))
            return false;
    if (count == QUEUE_CAPACITY)
        return false;
    snprintf(items[count].id, sizeof(items[count].id), "%s", id);
    items[count].result = QUEUE_PENDING;
    items[count].error = 0;
    count++;
    return true;
}

int queueCount(void)
{
    return finished ? 0 : count;
}

const char *queueId(int index)
{
    return items[index].id;
}

void queueSetResult(int index, QueueResult result, int error)
{
    items[index].result = result;
    items[index].error = error;
}

QueueResult queueResult(int index)
{
    return items[index].result;
}

int queueError(int index)
{
    return items[index].error;
}

int queueTally(QueueResult result)
{
    int total = 0;
    for (int i = 0; i < count; i++)
        total += items[i].result == result;
    return total;
}

int queueNextDone(int after)
{
    for (int i = after + 1; i < count; i++)
        if (items[i].result == QUEUE_DONE)
            return i;
    return -1;
}

void queueFinish(void)
{
    finished = true;
}

bool queueFinished(void)
{
    return finished;
}

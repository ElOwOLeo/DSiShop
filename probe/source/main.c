#include <stdio.h>

#include <nds.h>

#include "config.h"
#include "net.h"

static size_t received;

static void vblank(void)
{
    frameCount++;
}

static bool sink(const void *data, size_t length, void *context)
{
    received += length;
    return true;
}

int main(void)
{
    defaultExceptionHandler();
    consoleDemoInit();
    irqSet(IRQ_VBLANK, vblank);
    iprintf("BOOT OK %s\nWi-Fi...\n", isDSiMode() ? "DSi" : "DS");
    NetError error = netStart(NULL);
    iprintf("start: %d\n", error);
    if (error == NET_OK)
    {
        unsigned since = frameCount;
        error = netGet(STORE_BASE_URL "catalog.json", sink, NULL, NULL);
        iprintf("get: %d\nbytes: %u\nseconds: %u\n", error, (unsigned)received, (frameCount - since) / 60);
    }
    iprintf(error == NET_OK ? "HTTPS OK\n" : "HTTPS FAILED\n");
    while (pmMainLoop())
    {
        swiWaitForVBlank();
        scanKeys();
        if (keysDown() & KEY_START)
            break;
    }
    netShutdown();
    return 0;
}

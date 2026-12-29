#include <nds.h>
#include <stdio.h>

#include "config.h"

int main(void)
{
    consoleDemoInit();

    printf("DSshop %s\n\n", STORE_VERSION);
    printf("TWL mode: %s\n\n", isDSiMode() ? "YES" : "NO");
    printf("%s\n\n", STORE_BASE_URL);
    printf("START: exit\n");

    while (1)
    {
        swiWaitForVBlank();
        scanKeys();
        if (keysDown() & KEY_START)
            break;
    }

    return 0;
}

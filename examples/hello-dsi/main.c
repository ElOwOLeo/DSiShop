#include <nds.h>
#include <stdio.h>

int main(void)
{
    int touches = 0;

    consoleDemoInit();
    printf("Hola DSi!\n\nToca la pantalla.\nSTART: salir\n");

    while (1)
    {
        swiWaitForVBlank();
        scanKeys();
        if (keysDown() & KEY_TOUCH)
            printf("\x1b[8;0HToques: %d", ++touches);
        if (keysDown() & KEY_START)
            break;
    }

    return 0;
}

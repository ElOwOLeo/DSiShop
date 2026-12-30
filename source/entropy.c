#include <string.h>
#include <time.h>

#include <nds.h>
#include <calico.h>
#include <mbedtls/platform_time.h>

int mbedtls_hardware_poll(void *data, unsigned char *output, size_t length, size_t *written)
{
    static uint32_t state = 0x9E3779B9;
    for (size_t i = 0; i < length; i++)
    {
        state ^= (uint32_t)tickGetCount() + REG_VCOUNT + (uint32_t)time(NULL);
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        output[i] = state >> 24;
    }
    *written = length;
    return 0;
}

mbedtls_ms_time_t mbedtls_ms_time(void)
{
    return (mbedtls_ms_time_t)time(NULL) * 1000;
}

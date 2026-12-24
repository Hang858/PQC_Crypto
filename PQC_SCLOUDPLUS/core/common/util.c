#include "util.h"
#include <string.h>

uint8_t scloudplus_verify(const uint8_t *a, const uint8_t *b, size_t len)
{
    uint32_t diff = 0u;
    for (size_t i = 0; i < len; i++) {
        diff |= (uint32_t)(a[i] ^ b[i]);
    }
    return (uint8_t)(0u - ((diff | (0u - diff)) >> 31));
}

void scloudplus_cmov(uint8_t *r, const uint8_t *a, const uint8_t *b, size_t len, uint8_t mask)
{
    const uint8_t keep = (uint8_t)~mask;
    for (size_t i = 0; i < len; i++) {
        r[i] = (uint8_t)((keep & a[i]) | (mask & b[i]));
    }
}

void scloudplus_secure_zeroize(void *ptr, size_t len)
{
    volatile uint8_t *p = (volatile uint8_t *)ptr;
    while (len-- != 0u) {
        *p++ = 0u;
    }
}

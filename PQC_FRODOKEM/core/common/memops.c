#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
#include "memops.h"

void* memcpy(void* dest, const void* src, size_t size) {
    uint8_t* d = (uint8_t*)dest;
    const uint8_t* s = (const uint8_t*)src;

    if (size == 0 || dest == src) {
        return dest;
    }

    if ((((uintptr_t)d ^ (uintptr_t)s) & 3U) == 0U) {
        while (size > 0 && (((uintptr_t)d & 3U) != 0U)) {
            *d++ = *s++;
            size--;
        }

        uint32_t* dw = (uint32_t*)d;
        const uint32_t* sw = (const uint32_t*)s;

        while (size >= 16) {
            uint32_t w0 = sw[0], w1 = sw[1], w2 = sw[2], w3 = sw[3];
            dw[0] = w0; dw[1] = w1; dw[2] = w2; dw[3] = w3;
            dw += 4;
            sw += 4;
            size -= 16;
        }
        while (size >= 4) {
            *dw++ = *sw++;
            size -= 4;
        }

        d = (uint8_t*)dw;
        s = (const uint8_t*)sw;
    }

    while (size--) {
        *d++ = *s++;
    }

    return dest;
}

void* memset(void* dest, int value, size_t size) {
    uint8_t* d = (uint8_t*)dest;
    uint8_t byte_value = (uint8_t)value;
    uint32_t word_value = ((uint32_t)byte_value << 24) | ((uint32_t)byte_value << 16) |
                          ((uint32_t)byte_value << 8) | byte_value;

    while (size > 0 && ((uintptr_t)d & 3U) != 0U) {
        *d++ = byte_value;
        size--;
    }

    uint32_t* dw = (uint32_t*)d;
    while (size >= 16) {
        dw[0] = word_value; dw[1] = word_value; dw[2] = word_value; dw[3] = word_value;
        dw += 4;
        size -= 16;
    }
    while (size >= 4) {
        *dw++ = word_value;
        size -= 4;
    }

    d = (uint8_t*)dw;
    while (size--) {
        *d++ = byte_value;
    }

    return dest;
}

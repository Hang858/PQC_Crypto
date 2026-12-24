#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
#include <stdint.h>
#include <stddef.h>
#include "memops.h"

/* [核验说明] 去掉原有的 __attribute__((optimize("O0"))) 并禁止循环识别为 memcpy/memset 自身调用。
 * 当源/目的 4 字节对齐一致时，采用 4 字（16 字节）展开的 32 位拷贝与填充；未对齐字节安全回退。 */
void *memcpy(void *dest, const void *src, size_t size) {
    uint8_t *d = (uint8_t *)dest;
    const uint8_t *s = (const uint8_t *)src;

    if (size == 0U || dest == src) {
        return dest;
    }

    if ((((uintptr_t)d ^ (uintptr_t)s) & 3U) == 0U) {
        while (size > 0U && (((uintptr_t)d & 3U) != 0U)) {
            *d++ = *s++;
            --size;
        }
        uint32_t *dw = (uint32_t *)(void *)d;
        const uint32_t *sw = (const uint32_t *)(const void *)s;
        while (size >= 16U) {
            uint32_t w0 = sw[0];
            uint32_t w1 = sw[1];
            uint32_t w2 = sw[2];
            uint32_t w3 = sw[3];
            dw[0] = w0;
            dw[1] = w1;
            dw[2] = w2;
            dw[3] = w3;
            dw += 4;
            sw += 4;
            size -= 16U;
        }
        while (size >= 4U) {
            *dw++ = *sw++;
            size -= 4U;
        }
        d = (uint8_t *)dw;
        s = (const uint8_t *)sw;
    }

    while (size > 0U) {
        *d++ = *s++;
        --size;
    }

    return dest;
}

void *memset(void *dest, int value, size_t size) {
    uint8_t *d = (uint8_t *)dest;
    uint8_t byte_value = (uint8_t)value;
    uint32_t word_value = ((uint32_t)byte_value << 24) |
                          ((uint32_t)byte_value << 16) |
                          ((uint32_t)byte_value << 8)  |
                          (uint32_t)byte_value;

    while (size > 0U && (((uintptr_t)d & 3U) != 0U)) {
        *d++ = byte_value;
        --size;
    }

    uint32_t *dw = (uint32_t *)(void *)d;
    while (size >= 16U) {
        dw[0] = word_value;
        dw[1] = word_value;
        dw[2] = word_value;
        dw[3] = word_value;
        dw += 4;
        size -= 16U;
    }
    while (size >= 4U) {
        *dw++ = word_value;
        size -= 4U;
    }

    d = (uint8_t *)dw;
    while (size > 0U) {
        *d++ = byte_value;
        --size;
    }

    return dest;
}

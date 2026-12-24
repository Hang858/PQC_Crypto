#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
#include "compat.h"
#include "verify.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static inline uint32_t ver_load32_aligned(const uint8_t *p) {
    uint32_t w;
#if defined(__GNUC__) || defined(__clang__)
    memcpy(&w, __builtin_assume_aligned(p, 4), sizeof(w));
#else
    memcpy(&w, p, sizeof(w));
#endif
    return w;
}

static inline void ver_store32_aligned(uint8_t *p, uint32_t w) {
#if defined(__GNUC__) || defined(__clang__)
    memcpy(__builtin_assume_aligned(p, 4), &w, sizeof(w));
#else
    memcpy(p, &w, sizeof(w));
#endif
}

int verify(const uint8_t *a, const uint8_t *b, size_t len) {
    size_t i = 0;
    uint32_t acc = 0;

    if ((((uintptr_t)a | (uintptr_t)b) & 3U) == 0U) {
        for (; i + 4U <= len; i += 4U) {
            acc |= ver_load32_aligned(a + i) ^ ver_load32_aligned(b + i);
        }
    }
    for (; i < len; ++i) {
        acc |= (uint32_t)(a[i] ^ b[i]);
    }

    /* Fold to 1-bit constant-time result: 0 if equal, 1 if any bit differs. */
    PQCLEAN_PREVENT_BRANCH_HACK(acc);
    return (int)((acc | (0U - acc)) >> 31);
}

void cmov(uint8_t *r, const uint8_t *x, size_t len, uint8_t b) {
    size_t i = 0;
    uint8_t mask;

    PQCLEAN_PREVENT_BRANCH_HACK(b);
    mask = (uint8_t)(-b);
    if ((((uintptr_t)r | (uintptr_t)x) & 3U) == 0U) {
        uint32_t wmask = (uint32_t)mask | ((uint32_t)mask << 8) |
                         ((uint32_t)mask << 16) | ((uint32_t)mask << 24);
        for (; i + 4U <= len; i += 4U) {
            uint32_t wr = ver_load32_aligned(r + i);
            uint32_t wx = ver_load32_aligned(x + i);
            ver_store32_aligned(r + i, wr ^ (wmask & (wr ^ wx)));
        }
    }
    for (; i < len; ++i) {
        r[i] ^= mask & (r[i] ^ x[i]);
    }
}

void cmov_int16(int16_t *r, int16_t v, uint16_t b) {
    uint16_t mask;

    PQCLEAN_PREVENT_BRANCH_HACK(b);
    mask = (uint16_t)(-b);
    *r = (int16_t)(*r ^ (mask & ((uint16_t)*r ^ (uint16_t)v)));
}

void verify_zeroize(void *ptr, size_t len) {
    volatile uint8_t *p = (volatile uint8_t *)ptr;

    while (len > 0U && (((uintptr_t)p & 3U) != 0U)) {
        *p++ = 0U;
        --len;
    }
    volatile uint32_t *pw = (volatile uint32_t *)(void *)p;
    while (len >= 16U) {
        pw[0] = 0U;
        pw[1] = 0U;
        pw[2] = 0U;
        pw[3] = 0U;
        pw += 4;
        len -= 16U;
    }
    while (len >= 4U) {
        *pw++ = 0U;
        len -= 4U;
    }
    p = (volatile uint8_t *)pw;
    while (len > 0U) {
        *p++ = 0U;
        --len;
    }
}

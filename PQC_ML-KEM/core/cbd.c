#include "cbd.h"
#include "compat.h"
#include "params.h"
#include "reduce.h"
#include <stdint.h>
#include <string.h>

static inline uint32_t load32_littleendian(const uint8_t x[4]) {
    uint32_t r;
#if defined(__GNUC__) || defined(__clang__)
    if ((((uintptr_t)x & 3U) == 0U)) {
        memcpy(&r, __builtin_assume_aligned(x, 4), sizeof(r));
        return r;
    }
#endif
    memcpy(&r, x, sizeof(r));
    return r;
}

static inline uint32_t load24_littleendian(const uint8_t x[3]) {
    return (uint32_t)x[0] | ((uint32_t)x[1] << 8) | ((uint32_t)x[2] << 16);
}

static inline void store_pair_i16(int16_t *dst, int16_t c0, int16_t c1) {
    uint32_t w = (uint32_t)(uint16_t)c0 | ((uint32_t)(uint16_t)c1 << 16);
#if defined(__GNUC__) || defined(__clang__)
    memcpy(__builtin_assume_aligned(dst, 4), &w, sizeof(w));
#else
    memcpy(dst, &w, sizeof(w));
#endif
}

static void cbd2(poly *r, const uint8_t buf[2 * KYBER_N / 4]) {
    int16_t *out = r->coeffs;
    for (unsigned int i = 0; i < KYBER_N / 8; ++i) {
        uint32_t t = load32_littleendian(buf + 4 * i);
        uint32_t d = (t & 0x55555555U) + ((t >> 1) & 0x55555555U);
        for (unsigned int j = 0; j < 8; j += 2) {
            int16_t c0 = (int16_t)(((d >> (4 * j)) & 3U) - ((d >> (4 * j + 2)) & 3U));
            int16_t c1 = (int16_t)(((d >> (4 * j + 4)) & 3U) - ((d >> (4 * j + 6)) & 3U));
            store_pair_i16(out + 8 * i + j, c0, c1);
        }
    }
}

static void cbd2_modq(poly *r, const uint8_t buf[2 * KYBER_N / 4]) {
    int16_t *out = r->coeffs;
    for (unsigned int i = 0; i < KYBER_N / 8; ++i) {
        uint32_t t = load32_littleendian(buf + 4 * i);
        uint32_t d = (t & 0x55555555U) + ((t >> 1) & 0x55555555U);
        for (unsigned int j = 0; j < 8; j += 2) {
            int16_t c0 = caddq((int16_t)(((d >> (4 * j)) & 3U) - ((d >> (4 * j + 2)) & 3U)));
            int16_t c1 = caddq((int16_t)(((d >> (4 * j + 4)) & 3U) - ((d >> (4 * j + 6)) & 3U)));
            store_pair_i16(out + 8 * i + j, c0, c1);
        }
    }
}

#if ENABLE_MLKEM_512
static void cbd3(poly *r, const uint8_t buf[3 * KYBER_N / 4]) {
    int16_t *out = r->coeffs;
    for (unsigned int i = 0; i < KYBER_N / 4; ++i) {
        uint32_t t = load24_littleendian(buf + 3 * i);
        uint32_t d = (t & 0x00249249U) + ((t >> 1) & 0x00249249U) + ((t >> 2) & 0x00249249U);
        int16_t c0 = (int16_t)((d & 7U) - ((d >> 3) & 7U));
        int16_t c1 = (int16_t)(((d >> 6) & 7U) - ((d >> 9) & 7U));
        int16_t c2 = (int16_t)(((d >> 12) & 7U) - ((d >> 15) & 7U));
        int16_t c3 = (int16_t)(((d >> 18) & 7U) - ((d >> 21) & 7U));
        store_pair_i16(out + 4 * i + 0, c0, c1);
        store_pair_i16(out + 4 * i + 2, c2, c3);
    }
}

static void cbd3_modq(poly *r, const uint8_t buf[3 * KYBER_N / 4]) {
    int16_t *out = r->coeffs;
    for (unsigned int i = 0; i < KYBER_N / 4; ++i) {
        uint32_t t = load24_littleendian(buf + 3 * i);
        uint32_t d = (t & 0x00249249U) + ((t >> 1) & 0x00249249U) + ((t >> 2) & 0x00249249U);
        int16_t c0 = caddq((int16_t)((d & 7U) - ((d >> 3) & 7U)));
        int16_t c1 = caddq((int16_t)(((d >> 6) & 7U) - ((d >> 9) & 7U)));
        int16_t c2 = caddq((int16_t)(((d >> 12) & 7U) - ((d >> 15) & 7U)));
        int16_t c3 = caddq((int16_t)(((d >> 18) & 7U) - ((d >> 21) & 7U)));
        store_pair_i16(out + 4 * i + 0, c0, c1);
        store_pair_i16(out + 4 * i + 2, c2, c3);
    }
}
#endif

void poly_cbd_eta1(poly *r, const uint8_t buf[]) {
#if ENABLE_MLKEM_512
    if (g_curr_level == MLKEM_512) {
        cbd3(r, buf);
        return;
    }
#endif
    cbd2(r, buf);
}

void poly_cbd_eta1_modq(poly *r, const uint8_t buf[]) {
#if ENABLE_MLKEM_512
    if (g_curr_level == MLKEM_512) {
        cbd3_modq(r, buf);
        return;
    }
#endif
    cbd2_modq(r, buf);
}

void poly_cbd_eta2(poly *r, const uint8_t buf[]) {
    cbd2(r, buf);
}

void poly_add_cbd_eta2(poly *r, const uint8_t buf[]) {
    int16_t *out = r->coeffs;
    for (unsigned int i = 0; i < KYBER_N / 8; ++i) {
        uint32_t t = load32_littleendian(buf + 4 * i);
        uint32_t d = (t & 0x55555555U) + ((t >> 1) & 0x55555555U);
        for (unsigned int j = 0; j < 8; ++j) {
            int32_t e = (int32_t)((d >> (4 * j)) & 3U) - (int32_t)((d >> (4 * j + 2)) & 3U);
            out[8 * i + j] = freeze_near_q((int32_t)out[8 * i + j] + e);
        }
    }
}

void poly_add_cbd_eta2_frommsg(poly *r, const uint8_t buf[], const uint8_t msg[32]) {
    int16_t *out = r->coeffs;
    for (unsigned int i = 0; i < KYBER_N / 8; ++i) {
        uint32_t t = load32_littleendian(buf + 4 * i);
        uint32_t d = (t & 0x55555555U) + ((t >> 1) & 0x55555555U);
        uint32_t mb = msg[i];
        for (unsigned int j = 0; j < 8; ++j) {
            int32_t e = (int32_t)((d >> (4 * j)) & 3U) - (int32_t)((d >> (4 * j + 2)) & 3U);
            uint32_t bit = (mb >> j) & 1U;
            PQCLEAN_PREVENT_BRANCH_HACK(bit);
            int32_t mv = (int32_t)((0U - bit) & (uint32_t)((KYBER_Q + 1) / 2));
            out[8 * i + j] = freeze_near_q((int32_t)out[8 * i + j] + e + mv);
        }
    }
}

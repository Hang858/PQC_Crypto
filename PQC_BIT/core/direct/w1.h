#ifndef TS300V_W1_H
#define TS300V_W1_H
#include "poly.h"
#include "endian.h"

_Static_assert(BIT_MODE == 128 && BIT_Q == 7681 && BIT_W1_BITS == 5 &&
               BIT_H_INF == 3 && BIT_HINT_MODULUS == 21 && BIT_N == 256,
               "standard BiT-128 only");

static inline uint32_t pack4(const poly_coeff_t *a)
{
    return (uint32_t)a[0] | ((uint32_t)a[1] << 5) |
           ((uint32_t)a[2] << 10) | ((uint32_t)a[3] << 15);
}

static inline void store40(uint8_t *p, uint32_t lo, uint32_t hi)
{
    store32_le(p, lo | (hi << 20));
    p[4] = (uint8_t)(hi >> 12);
}

/* Exact decompose_hint for centered r in [-BIT_Q_HALF, BIT_Q_HALF] (8 RV32 insns). */
static inline poly_coeff_t decompose_hint_centered(poly_coeff_t r)
{
    int32_t ri = (int32_t)r;
    uint32_t val = (uint32_t)(ri + ((ri >> 31) & BIT_Q));
    uint32_t numerator = val + (BIT_GAMMA2 >> 1);
    int32_t hb =
        (int32_t)(((uint64_t)numerator * BIT_GAMMA2_BARRETT_MULT) >> BIT_GAMMA2_BARRETT_SHIFT);
    int32_t edgecase = (BIT_HINT_MODULUS - (hb + 1)) >> 31;
    hb -= BIT_HINT_MODULUS & edgecase;
    return (poly_coeff_t)hb;
}

/* Verify: centered w in [-3840, 3840], |h| <= 3 => raw hb + h in [-3, 24] folds mod 21
 * directly without a separate hb == 21 edgecase step (verified over all 53,767 pairs). */
static inline uint32_t recover_index(poly_coeff_t w, poly_coeff_t h)
{
    int32_t wi = (int32_t)w;
    uint32_t val = (uint32_t)(wi + ((wi >> 31) & BIT_Q));
    uint32_t numerator = val + (BIT_GAMMA2 >> 1);
    int32_t hb =
        (int32_t)(((uint64_t)numerator * BIT_GAMMA2_BARRETT_MULT) >> BIT_GAMMA2_BARRETT_SHIFT);
    int32_t v = hb + (int32_t)h;
    v += (v >> 31) & BIT_HINT_MODULUS;
    v -= BIT_HINT_MODULUS & ((BIT_HINT_MODULUS - 1 - v) >> 31);
    return (uint32_t)v;
}

static inline uint32_t recover4(const poly_coeff_t *a, const poly_coeff_t *h)
{
    return recover_index(a[0], h[0]) | (recover_index(a[1], h[1]) << 5) |
           (recover_index(a[2], h[2]) << 10) | (recover_index(a[3], h[3]) << 15);
}

/* Verify: fused high-bit recovery + 5-bit packing directly into challenge buffer. */
static inline void recover_w1(uint8_t *p, const polyveck *w, const polyveck *h)
{
    for (unsigned i = 0; i < BIT_K; ++i) {
        for (unsigned j = 0; j < BIT_N; j += 8, p += 5) {
            const poly_coeff_t *a = w->vec[i].coeffs + j;
            const poly_coeff_t *b = h->vec[i].coeffs + j;
            store40(p, recover4(a, b), recover4(a + 4, b + 4));
        }
    }
}

/* Sign: fused centered decompose_hint -> w1[] + 5-bit packing into challenge buffer in one pass. */
static inline void highbits_and_pack_w1(uint8_t *p, polyveck *w1, const polyveck *w)
{
    for (unsigned i = 0; i < BIT_K; ++i) {
        const poly_coeff_t *src = w->vec[i].coeffs;
        poly_coeff_t *dst = w1->vec[i].coeffs;
        for (unsigned j = 0; j < BIT_N; j += 8, p += 5) {
            poly_coeff_t h0 = decompose_hint_centered(src[j + 0]);
            poly_coeff_t h1 = decompose_hint_centered(src[j + 1]);
            poly_coeff_t h2 = decompose_hint_centered(src[j + 2]);
            poly_coeff_t h3 = decompose_hint_centered(src[j + 3]);
            poly_coeff_t h4 = decompose_hint_centered(src[j + 4]);
            poly_coeff_t h5 = decompose_hint_centered(src[j + 5]);
            poly_coeff_t h6 = decompose_hint_centered(src[j + 6]);
            poly_coeff_t h7 = decompose_hint_centered(src[j + 7]);
            dst[j + 0] = h0; dst[j + 1] = h1; dst[j + 2] = h2; dst[j + 3] = h3;
            dst[j + 4] = h4; dst[j + 5] = h5; dst[j + 6] = h6; dst[j + 7] = h7;
            uint32_t lo = (uint32_t)h0 | ((uint32_t)h1 << 5) | ((uint32_t)h2 << 10) | ((uint32_t)h3 << 15);
            uint32_t hi = (uint32_t)h4 | ((uint32_t)h5 << 5) | ((uint32_t)h6 << 10) | ((uint32_t)h7 << 15);
            store40(p, lo, hi);
        }
    }
}
#endif

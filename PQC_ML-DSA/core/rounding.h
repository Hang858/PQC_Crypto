#ifndef MLDSA_ROUNDING_H
#define MLDSA_ROUNDING_H

#include <stdint.h>
#include "params.h"
#include "rounding_def.h"

extern struct RoundingFunctions const* roundingfuncs[];

#define f_power2round(a0, a)    roundingfuncs[g_curr_level]->power2round(a0, a)
#define f_decompose(a0, a)      roundingfuncs[g_curr_level]->decompose(a0, a)
#define f_make_hint(a0, a1)     roundingfuncs[g_curr_level]->make_hint(a0, a1)
#define f_use_hint(a, hint)     roundingfuncs[g_curr_level]->use_hint(a, hint)

#define MLDSA_GAMMA2_88 ((Q - 1) / 88)
#define MLDSA_GAMMA2_32 ((Q - 1) / 32)

static inline int32_t mldsa_power2round_inline(int32_t *a0, int32_t a) {
    int32_t a1 = (a + (1 << (D - 1)) - 1) >> D;
    *a0 = a - (a1 << D);
    return a1;
}

static inline int32_t mldsa_decompose_88_inline(int32_t *a0, int32_t a) {
    int32_t a1;

    a1  = (a + 127) >> 7;
    a1  = (a1 * 11275 + (1 << 23)) >> 24;
    a1 ^= ((43 - a1) >> 31) & a1;

    *a0  = a - a1 * 2 * MLDSA_GAMMA2_88;
    *a0 -= (((Q - 1) / 2 - *a0) >> 31) & Q;
    return a1;
}

static inline int32_t mldsa_decompose_32_inline(int32_t *a0, int32_t a) {
    int32_t a1;

    a1  = (a + 127) >> 7;
    a1  = (a1 * 1025 + (1 << 21)) >> 22;
    a1 &= 15;

    *a0  = a - a1 * 2 * MLDSA_GAMMA2_32;
    *a0 -= (((Q - 1) / 2 - *a0) >> 31) & Q;
    return a1;
}

/* Constant-time (branchless) MakeHint:
 * Returns 1 iff (a0 > gamma2) || (a0 < -gamma2) || (a0 == -gamma2 && a1 != 0).
 * Valid for |a0| < 2^30 and gamma2 < 2^20. */
static inline uint32_t mldsa_make_hint_ct(int32_t a0, int32_t a1, int32_t gamma2) {
    uint32_t gt_or_lt = ((uint32_t)(gamma2 - a0) | (uint32_t)(a0 + gamma2)) >> 31;
    uint32_t u = (uint32_t)(a0 + gamma2);
    uint32_t eq_neg = (((u | (0U - u)) >> 31) ^ 1U);
    uint32_t v = (uint32_t)a1;
    uint32_t nz_a1 = (v | (0U - v)) >> 31;
    return gt_or_lt | (eq_neg & nz_a1);
}

static inline int32_t mldsa_use_hint_88_inline(int32_t a, uint32_t hint) {
    int32_t a0;
    int32_t a1 = mldsa_decompose_88_inline(&a0, a);

    if (hint == 0) {
        return a1;
    }
    if (a0 > 0) {
        return (a1 == 43) ? 0 : (a1 + 1);
    }
    return (a1 == 0) ? 43 : (a1 - 1);
}

static inline int32_t mldsa_use_hint_32_inline(int32_t a, uint32_t hint) {
    int32_t a0;
    int32_t a1 = mldsa_decompose_32_inline(&a0, a);

    if (hint == 0) {
        return a1;
    }
    if (a0 > 0) {
        return (a1 + 1) & 15;
    }
    return (a1 - 1) & 15;
}

#endif

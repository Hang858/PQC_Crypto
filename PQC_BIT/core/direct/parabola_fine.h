/*
 * Copyright (c) 2026 Hang Zhang.
 * Constant-time Q90 fine-grid border repair shared by C reference and AVX2
 * direct fixed-grid paraboloid samplers across BiT-128, BiT-256, and BiT-512.
 * Uses 32x32->64 widening limb multiplies for fast 32-bit MCU execution.
 */
#ifndef BIT_INTERNAL_PARABOLA_FINE_H
#define BIT_INTERNAL_PARABOLA_FINE_H

#include <stdint.h>
#include "u128.h"
#include "parabola_tables.h"
#include "params.h"

#define BIT_FINE_Q30 (UINT64_C(1) << 30)
#define BIT_FINE_Q60 (UINT64_C(1) << 60)
#define BIT_FINE_HALF_Q64 (UINT64_C(1) << 63)

static inline uint64_t bit_fine_equal_mask(unsigned a, unsigned b)
{
    return bit_ct_mask64((unsigned)(a == b));
}

static inline uint64_t bit_fine_mul30(uint64_t a, uint64_t b)
{
    return ((uint64_t)(uint32_t)a * (uint32_t)b + BIT_FINE_Q30 / 2) >> 30;
}

static inline uint64_t bit_fine_mul60(uint64_t a, uint64_t b)
{
    const uint32_t a0 = (uint32_t)a & (uint32_t)(BIT_FINE_Q30 - 1), a1 = (uint32_t)(a >> 30);
    const uint32_t b0 = (uint32_t)b & (uint32_t)(BIT_FINE_Q30 - 1), b1 = (uint32_t)(b >> 30);
    const uint64_t high1 = (uint64_t)a0 * b1 + (uint64_t)a1 * b0 + BIT_FINE_Q30 / 2;
    return (uint64_t)a1 * b1 + (high1 >> 30);
}

static bit_u128 bit_fine_mul90(bit_u128 a, bit_u128 b)
{
    const uint64_t alo = bit_u128_lo(a), ahi = bit_u128_hi(a);
    const uint64_t blo = bit_u128_lo(b), bhi = bit_u128_hi(b);
    const uint32_t a0 = (uint32_t)alo & (uint32_t)(BIT_FINE_Q30 - 1);
    const uint32_t a1 = (uint32_t)(alo >> 30) & (uint32_t)(BIT_FINE_Q30 - 1);
    const uint32_t a2 = (uint32_t)((alo >> 60) | (ahi << 4));
    const uint32_t b0 = (uint32_t)blo & (uint32_t)(BIT_FINE_Q30 - 1);
    const uint32_t b1 = (uint32_t)(blo >> 30) & (uint32_t)(BIT_FINE_Q30 - 1);
    const uint32_t b2 = (uint32_t)((blo >> 60) | (bhi << 4));

    const uint64_t high2 =
        (uint64_t)a0 * b2 + (uint64_t)a1 * b1 + (uint64_t)a2 * b0 + BIT_FINE_Q30 / 2;
    const uint64_t high3 = (uint64_t)a1 * b2 + (uint64_t)a2 * b1 + (high2 >> 30);
    const uint64_t high4 = (uint64_t)a2 * b2 + (high3 >> 30);
    return bit_u128_from_parts(high4 >> 34, (high4 << 30) | (high3 & (BIT_FINE_Q30 - 1)));
}

#if defined(BIT_FIXED_TS300V)
__attribute__((noinline))
#endif
static uint64_t bit_fine_select_seed(bit_u128 m)
{
    const uint64_t mhi = bit_u128_hi(m);
    const unsigned upper = (unsigned)(mhi >> 27);
    const unsigned index = 16u * upper + (((unsigned)(mhi >> 22) >> upper) & 15u);
#if defined(BIT_FIXED_TS300V)
    /* Pure-integer strict-T1 5-level binary mux tree (zero secret addresses, zero FP risk). */
    const uint32_t m0 = bit_ct_mask32(index & 1u);
    const uint32_t m1 = bit_ct_mask32((index >> 1) & 1u);
    const uint32_t m2 = bit_ct_mask32((index >> 2) & 1u);
    const uint32_t m3 = bit_ct_mask32((index >> 3) & 1u);
    const uint32_t m4 = bit_ct_mask32((index >> 4) & 1u);
    uint32_t g[4];
    for (unsigned k = 0; k < 4u; ++k) {
        const uint32_t *p = fine_seed + k * 8u;
        const uint32_t v0 = bit_ct_select32(p[0], p[1], m0);
        const uint32_t v1 = bit_ct_select32(p[2], p[3], m0);
        const uint32_t v2 = bit_ct_select32(p[4], p[5], m0);
        const uint32_t v3 = bit_ct_select32(p[6], p[7], m0);
        g[k] = bit_ct_select32(bit_ct_select32(v0, v1, m1),
                               bit_ct_select32(v2, v3, m1), m2);
    }
    return bit_ct_select32(bit_ct_select32(g[0], g[1], m3),
                           bit_ct_select32(g[2], g[3], m3), m4);
#else
    uint32_t seed = 0;
    for (unsigned i = 0; i < 32; ++i)
        seed |= fine_seed[i] & (uint32_t)bit_fine_equal_mask(i, index);
    return seed;
#endif
}

#if defined(BIT_FIXED_TS300V)
__attribute__((noinline))
#endif
static bit_u128 bit_fine_inverse_m(bit_u128 m)
{
    uint64_t r = bit_fine_select_seed(m);
    uint64_t a30 = bit_u128_lo(bit_u128_shr_1_63(bit_u128_add_u64(m, UINT64_C(1) << 59), 60));
    uint64_t a60 = bit_u128_lo(bit_u128_shr_1_63(bit_u128_add_u64(m, BIT_FINE_Q30 / 2), 30));
    a30 -= a30 >> 32;
    a60 -= a60 >> 62;
    for (unsigned i = 0; i < 2; ++i) {
        const uint64_t p = bit_fine_mul30(a30, bit_fine_mul30(r, r));
        r = (bit_fine_mul30(r, 3 * BIT_FINE_Q30 - p) + 1) >> 1;
    }
    r <<= 30;
    const uint64_t p60 = bit_fine_mul60(a60, bit_fine_mul60(r, r));
    r = (bit_fine_mul60(r, 3 * BIT_FINE_Q60 - p60) + 1) >> 1;

    const bit_u128 r90 = bit_u128_shl_1_63(bit_u128_from_u64(r), 30);
    const bit_u128 p90 = bit_fine_mul90(m, bit_fine_mul90(r90, r90));
    const bit_u128 three_q90 = bit_u128_from_parts(UINT64_C(3) << 26, 0);
    return bit_u128_shr_1_63(
        bit_u128_add_u64(bit_fine_mul90(r90, bit_u128_sub(three_q90, p90)), 1), 1);
}

static bit_u128 bit_fine_alternating(const bit_u128 *coefficient, unsigned count, bit_u128 z)
{
    bit_u128 acc = coefficient[count - 1];
    for (unsigned i = count - 1; i > 0; --i)
        acc = bit_u128_sub(coefficient[i - 1], bit_fine_mul90(acc, z));
    return acc;
}

static void bit_fine_select_rotation(unsigned axis, bit_u128 rotation[4])
{
    for (unsigned j = 0; j < 4; ++j)
        rotation[j] = bit_u128_from_u64(0);
    for (unsigned i = 0; i < 4; ++i) {
        const uint64_t word = bit_fine_equal_mask(i, axis);
        const bit_u128 keep = bit_u128_from_mask64(word);
        for (unsigned j = 0; j < 4; ++j)
            rotation[j] = bit_u128_or(rotation[j], bit_u128_and(fine_rotation[i][j], keep));
    }
}

static inline bit_u128 bit_fine_round_lt64(bit_u128 magnitude, unsigned negative, unsigned shift)
{
    const uint64_t bias = bit_ct_shl64(UINT64_C(1), shift - 1u) - (uint64_t)negative;
    return bit_u128_shr_1_63(bit_u128_add_u64(magnitude, bias), shift);
}

static inline int32_t bit_fine_round_64(bit_u128 magnitude, unsigned negative)
{
    const uint64_t bias = BIT_FINE_HALF_Q64 - (uint64_t)negative;
    return (int32_t)bit_u128_hi(bit_u128_add_u64(magnitude, bias));
}

typedef struct {
    bit_u128 magnitude;
    unsigned negative;
} bit_fine_coordinate;

#if defined(BIT_FIXED_TS300V)
__attribute__((noinline))
#endif
static void bit_direct_fine_pair(bit_u128 gap, bit_u128 angle, bit_fine_coordinate coord[2])
{
    const uint32_t gap_hi = (uint32_t)bit_u128_hi(gap);
    const unsigned exponent = (bit_ct_clz32(gap_hi) + 2u) >> 1;
    bit_u128 m = bit_u128_shr_1_63(
        bit_u128_add_u64(bit_u128_shl_1_63(gap, 2u * exponent), 32), 6);
    m = bit_u128_sub_u64(m, bit_u128_hi(m) >> 28);

    const unsigned fine_hi_shift = (BIT_DIRECT_FINE_ANGLE_BITS - 5u) - 64u;
    const unsigned sector = (unsigned)(bit_u128_hi(angle) >> fine_hi_shift);
    const bit_u128 low = bit_u128_from_parts(
        bit_u128_hi(angle) & ((UINT64_C(1) << fine_hi_shift) - 1), bit_u128_lo(angle));
    const bit_u128 num = bit_u128_sub(
        bit_u128_add_u64(bit_u128_shl_1_63(low, 1), 1),
        bit_u128_from_parts(UINT64_C(1) << fine_hi_shift, 0));
    const unsigned num_negative = (unsigned)(bit_u128_hi(num) >> 63);
    const bit_u128 t = bit_u128_shl_1_63(
        bit_u128_add_u64(bit_u128_xor(num, bit_u128_mask(num_negative)), num_negative),
        90u - (BIT_DIRECT_FINE_ANGLE_BITS - 5u));
    const unsigned j = sector & 7u;
    const unsigned swap = j >> 2;
    const unsigned negative = num_negative ^ swap;
    const bit_u128 turn = bit_u128_mask(negative);
    const unsigned axis = j ^ (7u & (0u - swap));
    bit_u128 rot[4];
    bit_fine_select_rotation(axis, rot);

    const bit_u128 z = bit_fine_mul90(t, t);
    const bit_u128 c = bit_fine_alternating(fine_cos, 7, z);
    const bit_u128 s = bit_fine_mul90(t, bit_fine_alternating(fine_sin, 6, z));
    const bit_u128 u = bit_fine_mul90(rot[0], c);
    const bit_u128 v = bit_fine_mul90(rot[1], s);
    const bit_u128 rot_sel =
        bit_u128_xor(rot[2], bit_u128_and(bit_u128_xor(rot[2], rot[3]), turn));
    const bit_u128 w = bit_fine_mul90(rot_sel, bit_u128_add(c, s));
    bit_u128 x = bit_u128_add(bit_u128_sub(u, v), bit_u128_and(bit_u128_shl_1_63(v, 1), turn));
    const bit_u128 yy = bit_u128_sub(bit_u128_sub(w, u), v);
    const bit_u128 alt_y = bit_u128_sub(bit_u128_sub(u, v), w);
    bit_u128 y = bit_u128_xor(yy, bit_u128_and(bit_u128_xor(yy, alt_y), turn));
    x = bit_u128_and(x, bit_u128_not(bit_u128_mask((unsigned)(bit_u128_hi(x) >> 63))));
    y = bit_u128_and(y, bit_u128_not(bit_u128_mask((unsigned)(bit_u128_hi(y) >> 63))));
    const bit_u128 gain = bit_fine_mul90(m, bit_fine_inverse_m(m));
    x = bit_fine_mul90(x, gain);
    y = bit_fine_mul90(y, gain);

    const unsigned quadrant = sector >> 3;
    const bit_u128 flip =
        bit_u128_and(bit_u128_xor(x, y), bit_u128_mask(swap ^ (quadrant & 1u)));
    const unsigned x_negative = ((quadrant + 1u) >> 1) & 1u;
    const unsigned y_negative = quadrant >> 1;
    const unsigned shift = BIT_DIRECT_FINE_SHIFT_BASE + exponent;
    coord[0].magnitude = bit_fine_round_lt64(bit_u128_xor(x, flip), x_negative, shift);
    coord[0].negative = x_negative;
    coord[1].magnitude = bit_fine_round_lt64(bit_u128_xor(y, flip), y_negative, shift);
    coord[1].negative = y_negative;
}

static inline unsigned bit_direct_fine_repair(const uint64_t compact_lo[BIT_DIRECT_REPAIR_LANES],
                                       const uint32_t compact_hi[BIT_DIRECT_REPAIR_LANES],
                                       const uint64_t compact_ang[BIT_DIRECT_REPAIR_LANES],
                                       const uint64_t suffix[BIT_DIRECT_REPAIR_LANES],
                                       int32_t rep0[BIT_DIRECT_REPAIR_LANES],
                                       int32_t rep1[BIT_DIRECT_REPAIR_LANES])
{
    const uint64_t coarse_mask = (UINT64_C(1) << BIT_DIRECT_COARSE_ANGLE_BITS) - 1;
    const uint64_t suf_mask = (UINT64_C(1) << BIT_DIRECT_SUFFIX_BITS) - 1;
    unsigned unresolved = 0;

    for (unsigned slot = 0; slot < BIT_DIRECT_REPAIR_LANES; ++slot) {
        const uint32_t hi = compact_hi[slot];
        const unsigned live = (unsigned)(hi >= 4);
        const bit_u128 gap =
            bit_u128_from_parts((uint64_t)(hi | (4u & (live - 1u))), compact_lo[slot]);
        const bit_u128 angle = bit_u128_or(
            bit_u128_shl_1_63(bit_u128_from_u64(compact_ang[slot] & coarse_mask),
                              BIT_DIRECT_SUFFIX_BITS),
            bit_u128_from_u64(suffix[slot] & suf_mask));
        bit_fine_coordinate coord[2];
        int32_t out[2];
        bit_direct_fine_pair(gap, angle, coord);
        for (unsigned k = 0; k < 2; ++k) {
            const bit_u128 mag = coord[k].magnitude;
            const unsigned negative = coord[k].negative;
            const int32_t rounded = bit_fine_round_64(mag, negative);
            const uint64_t delta = bit_u128_lo(mag) - BIT_FINE_HALF_Q64;
            unresolved |=
                (unsigned)bit_ct_le_u64(delta + BIT_DIRECT_FINE_WINDOW,
                                        2u * BIT_DIRECT_FINE_WINDOW) &
                live;
            out[k] = rounded * ((int32_t)live - 2 * (int32_t)(negative & live));
        }
        rep0[slot] = out[0];
        rep1[slot] = out[1];
    }
    return unresolved;
}

#endif /* BIT_INTERNAL_PARABOLA_FINE_H */

/*
 * Copyright (c) 2026 Hang Zhang.
 * Portable constant-time unsigned 128-bit arithmetic (native __int128 on 64-bit
 * targets, 32-bit-clean {lo, hi} fallback on RV32IM / ARM Cortex-M4) and
 * overflow-free direct-paraboloid energy/coin primitives.
 */
#ifndef BIT_U128_H
#define BIT_U128_H

#include <stdint.h>
#include "ct.h"

#if defined(__SIZEOF_INT128__) && !defined(BIT_FORCE_PORTABLE_U128)
#define BIT_HAS_NATIVE_U128 1
__extension__ typedef unsigned __int128 bit_u128;
#define BIT_U128_C(hi, lo) (((bit_u128)UINT64_C(hi) << 64) | UINT64_C(lo))
#else
#define BIT_HAS_NATIVE_U128 0
typedef struct {
    uint64_t lo;
    uint64_t hi;
} bit_u128;
#define BIT_U128_C(hi, lo) { UINT64_C(lo), UINT64_C(hi) }
#endif

static inline bit_u128 bit_u128_from_parts(uint64_t hi, uint64_t lo)
{
#if BIT_HAS_NATIVE_U128
    return ((bit_u128)hi << 64) | lo;
#else
    bit_u128 r;
    r.lo = lo;
    r.hi = hi;
    return r;
#endif
}

static inline bit_u128 bit_u128_from_u64(uint64_t lo)
{
    return bit_u128_from_parts(0, lo);
}

static inline uint64_t bit_u128_lo(bit_u128 a)
{
#if BIT_HAS_NATIVE_U128
    return (uint64_t)a;
#else
    return a.lo;
#endif
}

static inline uint64_t bit_u128_hi(bit_u128 a)
{
#if BIT_HAS_NATIVE_U128
    return (uint64_t)(a >> 64);
#else
    return a.hi;
#endif
}

static inline bit_u128 bit_u128_from_mask64(uint64_t m)
{
    return bit_u128_from_parts(m, m);
}

static inline bit_u128 bit_u128_mask(unsigned bit)
{
    return bit_u128_from_mask64(bit_ct_mask64(bit));
}

#if !BIT_HAS_NATIVE_U128
/* Branchless 64-bit comparisons and carry/borrow helpers for 32-bit MCUs.
 * GCC 14 lowers direct uint64_t '<' comparisons to multi-branch sequences on RV32. */
static inline uint32_t bit_ct_lt_u64(uint64_t a, uint64_t b)
{
    const uint32_t al = (uint32_t)a, ah = (uint32_t)(a >> 32);
    const uint32_t bl = (uint32_t)b, bh = (uint32_t)(b >> 32);
    const uint32_t hi_lt = bit_ct_barrier_u32((uint32_t)(ah < bh));
    const uint32_t hi_eq = bit_ct_barrier_u32((uint32_t)(ah == bh));
    const uint32_t lo_lt = bit_ct_barrier_u32((uint32_t)(al < bl));
    return hi_lt | (hi_eq & lo_lt);
}

static inline uint32_t bit_ct_le_u64(uint64_t a, uint64_t b)
{
    return bit_ct_lt_u64(b, a) ^ 1u;
}

static inline uint32_t bit_ct_eq_u64(uint64_t a, uint64_t b)
{
    const uint32_t d = ((uint32_t)a ^ (uint32_t)b) | ((uint32_t)(a >> 32) ^ (uint32_t)(b >> 32));
    return bit_ct_barrier_u32((uint32_t)(d == 0u));
}

static inline uint32_t bit_ct_add64_carry(uint64_t a, uint64_t b, uint64_t *sum)
{
    const uint32_t al = (uint32_t)a, ah = (uint32_t)(a >> 32);
    const uint32_t bl = (uint32_t)b, bh = (uint32_t)(b >> 32);
    const uint32_t sl = al + bl;
    const uint32_t c0 = bit_ct_barrier_u32((uint32_t)(sl < al));
    const uint32_t t = ah + bh;
    const uint32_t c1 = bit_ct_barrier_u32((uint32_t)(t < ah));
    const uint32_t sh = t + c0;
    const uint32_t c2 = bit_ct_barrier_u32((uint32_t)(sh < t));
    *sum = ((uint64_t)sh << 32) | sl;
    return c1 | c2;
}

static inline uint32_t bit_ct_sub64_borrow(uint64_t a, uint64_t b, uint64_t *diff)
{
    const uint32_t al = (uint32_t)a, ah = (uint32_t)(a >> 32);
    const uint32_t bl = (uint32_t)b, bh = (uint32_t)(b >> 32);
    const uint32_t dl = al - bl;
    const uint32_t b0 = bit_ct_barrier_u32((uint32_t)(al < bl));
    const uint32_t t = ah - bh;
    const uint32_t b1 = bit_ct_barrier_u32((uint32_t)(ah < bh));
    const uint32_t dh = t - b0;
    const uint32_t b2 = bit_ct_barrier_u32((uint32_t)(t < b0));
    *diff = ((uint64_t)dh << 32) | dl;
    return b1 | b2;
}

static inline uint64_t bit_ct_shl64(uint64_t x, unsigned s)
{
    const uint32_t lo = (uint32_t)x, hi = (uint32_t)(x >> 32);
    const unsigned bits = s & 31u;
    const uint32_t upper = bit_ct_mask32((unsigned)(s >= 32u));
    const uint32_t lo_sh = lo << bits;
    const uint32_t hi_sh = (hi << bits) | ((lo >> (31u - bits)) >> 1);
    return ((uint64_t)bit_ct_select32(hi_sh, lo_sh, upper) << 32) | (lo_sh & ~upper);
}

static inline uint64_t bit_ct_shr64(uint64_t x, unsigned s)
{
    const uint32_t lo = (uint32_t)x, hi = (uint32_t)(x >> 32);
    const unsigned bits = s & 31u;
    const uint32_t upper = bit_ct_mask32((unsigned)(s >= 32u));
    const uint32_t lo_sh = (lo >> bits) | ((hi << (31u - bits)) << 1);
    const uint32_t hi_sh = hi >> bits;
    return ((uint64_t)(hi_sh & ~upper) << 32) | bit_ct_select32(lo_sh, hi_sh, upper);
}
#else
static inline uint32_t bit_ct_lt_u64(uint64_t a, uint64_t b)
{
    return (uint32_t)(a < b);
}

static inline uint32_t bit_ct_le_u64(uint64_t a, uint64_t b)
{
    return (uint32_t)(a <= b);
}

static inline uint32_t bit_ct_eq_u64(uint64_t a, uint64_t b)
{
    return (uint32_t)(a == b);
}

static inline uint32_t bit_ct_sub64_borrow(uint64_t a, uint64_t b, uint64_t *diff)
{
    *diff = a - b;
    return (uint32_t)(a < b);
}

static inline uint64_t bit_ct_shl64(uint64_t x, unsigned s)
{
    return x << s;
}

static inline uint64_t bit_ct_shr64(uint64_t x, unsigned s)
{
    return x >> s;
}
#endif

static inline bit_u128 bit_u128_add(bit_u128 a, bit_u128 b)
{
#if BIT_HAS_NATIVE_U128
    return a + b;
#else
    bit_u128 r;
    const uint32_t c = bit_ct_add64_carry(a.lo, b.lo, &r.lo);
    r.hi = a.hi + b.hi + (uint64_t)c;
    return r;
#endif
}

static inline bit_u128 bit_u128_add_u64(bit_u128 a, uint64_t b)
{
#if BIT_HAS_NATIVE_U128
    return a + b;
#else
    bit_u128 r;
    const uint32_t c = bit_ct_add64_carry(a.lo, b, &r.lo);
    r.hi = a.hi + (uint64_t)c;
    return r;
#endif
}

static inline bit_u128 bit_u128_sub(bit_u128 a, bit_u128 b)
{
#if BIT_HAS_NATIVE_U128
    return a - b;
#else
    bit_u128 r;
    const uint32_t borrow = bit_ct_sub64_borrow(a.lo, b.lo, &r.lo);
    r.hi = a.hi - b.hi - (uint64_t)borrow;
    return r;
#endif
}

static inline bit_u128 bit_u128_sub_u64(bit_u128 a, uint64_t b)
{
#if BIT_HAS_NATIVE_U128
    return a - b;
#else
    bit_u128 r;
    const uint32_t borrow = bit_ct_sub64_borrow(a.lo, b, &r.lo);
    r.hi = a.hi - (uint64_t)borrow;
    return r;
#endif
}

static inline bit_u128 bit_u128_and(bit_u128 a, bit_u128 b)
{
#if BIT_HAS_NATIVE_U128
    return a & b;
#else
    bit_u128 r;
    r.lo = a.lo & b.lo;
    r.hi = a.hi & b.hi;
    return r;
#endif
}

static inline bit_u128 bit_u128_or(bit_u128 a, bit_u128 b)
{
#if BIT_HAS_NATIVE_U128
    return a | b;
#else
    bit_u128 r;
    r.lo = a.lo | b.lo;
    r.hi = a.hi | b.hi;
    return r;
#endif
}

static inline bit_u128 bit_u128_xor(bit_u128 a, bit_u128 b)
{
#if BIT_HAS_NATIVE_U128
    return a ^ b;
#else
    bit_u128 r;
    r.lo = a.lo ^ b.lo;
    r.hi = a.hi ^ b.hi;
    return r;
#endif
}

static inline bit_u128 bit_u128_not(bit_u128 a)
{
#if BIT_HAS_NATIVE_U128
    return ~a;
#else
    bit_u128 r;
    r.lo = ~a.lo;
    r.hi = ~a.hi;
    return r;
#endif
}

/* Branchless shifts for 1 <= s <= 63. */
static inline bit_u128 bit_u128_shl_1_63(bit_u128 a, unsigned s)
{
#if BIT_HAS_NATIVE_U128
    return a << s;
#else
    bit_u128 r;
#if defined(__GNUC__) || defined(__clang__)
    if (__builtin_constant_p(s)) {
        r.hi = (a.hi << s) | (a.lo >> (64u - s));
        r.lo = a.lo << s;
        return r;
    }
#endif
    r.hi = bit_ct_shl64(a.hi, s) | bit_ct_shr64(a.lo, 64u - s);
    r.lo = bit_ct_shl64(a.lo, s);
    return r;
#endif
}

static inline bit_u128 bit_u128_shr_1_63(bit_u128 a, unsigned s)
{
#if BIT_HAS_NATIVE_U128
    return a >> s;
#else
    bit_u128 r;
#if defined(__GNUC__) || defined(__clang__)
    if (__builtin_constant_p(s)) {
        r.lo = (a.lo >> s) | (a.hi << (64u - s));
        r.hi = a.hi >> s;
        return r;
    }
#endif
    r.lo = bit_ct_shr64(a.lo, s) | bit_ct_shl64(a.hi, 64u - s);
    r.hi = bit_ct_shr64(a.hi, s);
    return r;
#endif
}

/* 64x64 -> 128 product using 32x32->64 hardware widening multiplies on 32-bit MCUs. */
static inline bit_u128 bit_u128_mul64(uint64_t a, uint64_t b)
{
#if BIT_HAS_NATIVE_U128
    return (bit_u128)a * (bit_u128)b;
#else
    const uint32_t al = (uint32_t)a, ah = (uint32_t)(a >> 32);
    const uint32_t bl = (uint32_t)b, bh = (uint32_t)(b >> 32);
    const uint64_t p00 = (uint64_t)al * bl;
    const uint64_t p01 = (uint64_t)al * bh;
    const uint64_t p10 = (uint64_t)ah * bl;
    const uint64_t p11 = (uint64_t)ah * bh;
    const uint64_t mid = (p00 >> 32) + (uint32_t)p01 + (uint32_t)p10;
    bit_u128 r;
    r.lo = (p00 & UINT64_C(0xFFFFFFFF)) | (mid << 32);
    r.hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
    return r;
#endif
}

static inline bit_u128 bit_u128_max(bit_u128 a, bit_u128 b)
{
    const uint64_t ah = bit_u128_hi(a), bh = bit_u128_hi(b);
    const uint64_t al = bit_u128_lo(a), bl = bit_u128_lo(b);
    const uint32_t lt = bit_ct_lt_u64(ah, bh) | (bit_ct_eq_u64(ah, bh) & bit_ct_lt_u64(al, bl));
    const uint64_t m = bit_ct_mask64(lt);
    const bit_u128 select = bit_u128_from_mask64(m);
    return bit_u128_or(bit_u128_and(a, bit_u128_not(select)), bit_u128_and(b, select));
}

/* Compute round(radius2 * ticks / 2^48) without 128-bit overflow. */
static inline bit_u128 bit_direct_rounded_energy(bit_u128 ticks, uint64_t radius2)
{
    const bit_u128 p_lo = bit_u128_mul64(bit_u128_lo(ticks), radius2);
    const bit_u128 p_hi = bit_u128_mul64(bit_u128_hi(ticks), radius2);
    const bit_u128 lo_rounded = bit_u128_shr_1_63(bit_u128_add_u64(p_lo, UINT64_C(1) << 47), 48);
    return bit_u128_add(bit_u128_shl_1_63(p_hi, 16), lo_rounded);
}

/* 96-bit one-sided-down Bernoulli coin: accept iff (U + 1) * f <= (2*w) * 2^144. */
static inline unsigned bit_direct_accept_coin96(uint64_t w, bit_u128 f, const uint64_t coin[2])
{
    const uint64_t a = bit_u128_lo(f), b = bit_u128_hi(f);
    const bit_u128 p0 = bit_u128_add_u64(bit_u128_mul64(coin[0], a), a);
    const bit_u128 p1 = bit_u128_add_u64(bit_u128_mul64(coin[0], b), b);
    const bit_u128 p2 = bit_u128_mul64(coin[1], a);
    const uint64_t p3 = coin[1] * b;
    const bit_u128 middle = bit_u128_add_u64(
        bit_u128_add_u64(bit_u128_from_u64(bit_u128_hi(p0)), bit_u128_lo(p1)),
        bit_u128_lo(p2));
    const uint64_t top = p3 + bit_u128_hi(p1) + bit_u128_hi(p2) + bit_u128_hi(middle);
    const uint64_t hi144 = top >> 16;
    const uint64_t lo144 = (top & UINT64_C(0xFFFF)) | bit_u128_lo(middle) | bit_u128_lo(p0);
    const uint64_t two_w = 2u * w;
    return (unsigned)(bit_ct_lt_u64(hi144, two_w) |
                      (bit_ct_eq_u64(hi144, two_w) & bit_ct_eq_u64(lo144, 0)));
}

#endif /* BIT_U128_H */

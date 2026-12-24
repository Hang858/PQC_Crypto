/*
 * Portable constant-time unsigned 128-bit arithmetic and branchless CLZ.
 * Uses native unsigned __int128 on 64-bit compilers when available, and an
 * exact two-limb uint64_t fallback on 32-bit targets such as RV32IMAC/ILP32.
 */
#ifndef BIT_U128_H
#define BIT_U128_H

#include <stdint.h>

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

static inline uint64_t bit_ct_mask64(unsigned bit)
{
    uint64_t m = UINT64_C(0) - (uint64_t)bit;
    __asm__("" : "+r"(m));
    return m;
}

static inline uint32_t bit_ct_mask32(unsigned bit)
{
    uint32_t m = UINT32_C(0) - (uint32_t)bit;
    __asm__("" : "+r"(m));
    return m;
}

/* Branchless leading-zero count for nonzero 32-bit inputs. */
static inline unsigned bit_ct_clz32(uint32_t x)
{
#if (defined(__aarch64__) || defined(__x86_64__) || defined(__riscv_zbb)) && \
    !defined(BIT_FORCE_PORTABLE_U128)
    return (unsigned)__builtin_clz(x);
#else
    unsigned n = 0;
    unsigned c;
    c = (unsigned)((x >> 16) == 0) << 4;
    n += c;
    x <<= c;
    c = (unsigned)((x >> 24) == 0) << 3;
    n += c;
    x <<= c;
    c = (unsigned)((x >> 28) == 0) << 2;
    n += c;
    x <<= c;
    c = (unsigned)((x >> 30) == 0) << 1;
    n += c;
    x <<= c;
    n += (unsigned)((x >> 31) == 0);
    return n;
#endif
}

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

static inline bit_u128 bit_u128_add(bit_u128 a, bit_u128 b)
{
#if BIT_HAS_NATIVE_U128
    return a + b;
#else
    bit_u128 r;
    r.lo = a.lo + b.lo;
    r.hi = a.hi + b.hi + (uint64_t)(r.lo < a.lo);
    return r;
#endif
}

static inline bit_u128 bit_u128_add_u64(bit_u128 a, uint64_t b)
{
#if BIT_HAS_NATIVE_U128
    return a + b;
#else
    bit_u128 r;
    r.lo = a.lo + b;
    r.hi = a.hi + (uint64_t)(r.lo < a.lo);
    return r;
#endif
}

static inline bit_u128 bit_u128_sub(bit_u128 a, bit_u128 b)
{
#if BIT_HAS_NATIVE_U128
    return a - b;
#else
    bit_u128 r;
    r.lo = a.lo - b.lo;
    r.hi = a.hi - b.hi - (uint64_t)(a.lo < b.lo);
    return r;
#endif
}

static inline bit_u128 bit_u128_sub_u64(bit_u128 a, uint64_t b)
{
#if BIT_HAS_NATIVE_U128
    return a - b;
#else
    bit_u128 r;
    r.lo = a.lo - b;
    r.hi = a.hi - (uint64_t)(a.lo < b);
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

/* Branchless left shift for 1 <= s <= 63. */
static inline bit_u128 bit_u128_shl_1_63(bit_u128 a, unsigned s)
{
#if BIT_HAS_NATIVE_U128
    return a << s;
#else
    bit_u128 r;
    r.hi = (a.hi << s) | (a.lo >> (64u - s));
    r.lo = a.lo << s;
    return r;
#endif
}

/* Branchless right shift for 1 <= s <= 63. */
static inline bit_u128 bit_u128_shr_1_63(bit_u128 a, unsigned s)
{
#if BIT_HAS_NATIVE_U128
    return a >> s;
#else
    bit_u128 r;
    r.lo = (a.lo >> s) | (a.hi << (64u - s));
    r.hi = a.hi >> s;
    return r;
#endif
}

static inline bit_u128 bit_u128_mul64(uint64_t a, uint64_t b)
{
#if BIT_HAS_NATIVE_U128
    return (bit_u128)a * (bit_u128)b;
#else
    const uint64_t al = (uint32_t)a, ah = a >> 32;
    const uint64_t bl = (uint32_t)b, bh = b >> 32;
    const uint64_t p00 = al * bl;
    const uint64_t p01 = al * bh;
    const uint64_t p10 = ah * bl;
    const uint64_t p11 = ah * bh;
    const uint64_t mid = (p00 >> 32) + (uint32_t)p01 + (uint32_t)p10;
    bit_u128 r;
    r.lo = (p00 & UINT64_C(0xFFFFFFFF)) | (mid << 32);
    r.hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
    return r;
#endif
}

static inline bit_u128 bit_u128_mul_u64(bit_u128 a, uint64_t b)
{
#if BIT_HAS_NATIVE_U128
    return a * (bit_u128)b;
#else
    bit_u128 r = bit_u128_mul64(a.lo, b);
    r.hi += a.hi * b;
    return r;
#endif
}

static inline bit_u128 bit_u128_max(bit_u128 a, bit_u128 b)
{
    const uint64_t ah = bit_u128_hi(a), bh = bit_u128_hi(b);
    const uint64_t al = bit_u128_lo(a), bl = bit_u128_lo(b);
    const uint64_t m = bit_ct_mask64((unsigned)((ah < bh) | ((ah == bh) & (al < bl))));
    const bit_u128 select = bit_u128_from_mask64(m);
    return bit_u128_or(bit_u128_and(a, bit_u128_not(select)), bit_u128_and(b, select));
}

#endif

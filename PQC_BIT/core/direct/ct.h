/*
 * Copyright (c) 2026 Hang Zhang.
 * Centralized constant-time barriers, masks, branchless CLZ, secure zeroization,
 * and Valgrind TIMECOP audit annotations for BiT.
 */
#ifndef BIT_CT_H
#define BIT_CT_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ==========================================================================
 * Valgrind TIMECOP Audit Annotations
 * ========================================================================== */
#ifndef BIT_TIMECOP
#define BIT_TIMECOP 0
#endif
#ifndef BIT_TIMECOP_HAETAE
#define BIT_TIMECOP_HAETAE 0
#endif
#if BIT_TIMECOP_HAETAE && !BIT_TIMECOP
#error "BIT_TIMECOP_HAETAE requires BIT_TIMECOP"
#endif

#if BIT_TIMECOP
#include <valgrind/memcheck.h>
#define BIT_CT_DECLASSIFY(p, n) ((void)VALGRIND_MAKE_MEM_DEFINED((p), (n)))
#else
#define BIT_CT_DECLASSIFY(p, n) ((void)0)
#endif

#if BIT_TIMECOP_HAETAE
#define BIT_CT_HAETAE_PUBLIC(p, n) BIT_CT_DECLASSIFY(p, n)
#else
#define BIT_CT_HAETAE_PUBLIC(p, n) ((void)0)
#endif

/* ==========================================================================
 * Compiler Value Barriers & Constant-Time Masks (Portable C99 + GCC/Clang)
 * ========================================================================== */
static inline uint32_t bit_ct_barrier_u32(uint32_t x)
{
#if defined(__GNUC__) || defined(__clang__)
    __asm__ __volatile__("" : "+r"(x));
#else
    volatile uint32_t v = x;
    x = v;
#endif
    return x;
}

static inline uint64_t bit_ct_barrier_u64(uint64_t x)
{
#if defined(__GNUC__) || defined(__clang__)
    __asm__ __volatile__("" : "+r"(x));
#else
    volatile uint64_t v = x;
    x = v;
#endif
    return x;
}

/* Returns all-ones mask if bit == 1, 0 if bit == 0.
 * Uses a non-volatile asm value barrier (preventing branch conversion while
 * allowing instruction scheduling and ILP across independent lanes). */
static inline uint32_t bit_ct_mask32(unsigned bit)
{
    uint32_t m = UINT32_C(0) - (uint32_t)bit;
#if defined(__GNUC__) || defined(__clang__)
    __asm__("" : "+r"(m));
#else
    volatile uint32_t v = m;
    m = v;
#endif
    return m;
}

static inline uint64_t bit_ct_mask64(unsigned bit)
{
    uint64_t m = UINT64_C(0) - (uint64_t)bit;
#if defined(__GNUC__) || defined(__clang__)
    __asm__("" : "+r"(m));
#else
    volatile uint64_t v = m;
    m = v;
#endif
    return m;
}

static inline uint32_t bit_ct_select32(uint32_t a, uint32_t b, uint32_t mask_b)
{
    return a ^ ((a ^ b) & mask_b);
}

static inline uint64_t bit_ct_select64(uint64_t a, uint64_t b, uint64_t mask_b)
{
    return a ^ ((a ^ b) & mask_b);
}

/* Branchless leading-zero count for nonzero 32-bit inputs (safe on 32-bit MCUs
 * lacking hardware CLZ as well as 64-bit x86_64/AArch64/RISC-V Zbb). */
static inline unsigned bit_ct_clz32(uint32_t x)
{
#if (defined(__aarch64__) || defined(__x86_64__) || defined(__riscv_zbb)) && \
    !defined(BIT_FORCE_PORTABLE_U128)
    unsigned n = (unsigned)__builtin_clz(x);
    __asm__("" : "+r"(n));
    return n;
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

/* Guaranteed non-elided memory zeroization (32-bit word fast path for embedded newlib-nano). */
static inline void bit_zeroize(void *ptr, size_t len)
{
    uint8_t *p = (uint8_t *)ptr;
    while (len != 0U && ((uintptr_t)p & 3U) != 0U) {
        *p++ = 0;
        --len;
    }
    uint32_t *w = (uint32_t *)p;
    while (len >= 16U) {
        w[0] = 0; w[1] = 0; w[2] = 0; w[3] = 0;
        w += 4;
        len -= 16U;
    }
    while (len >= 4U) {
        *w++ = 0;
        len -= 4U;
    }
    p = (uint8_t *)w;
    while (len != 0U) {
        *p++ = 0;
        --len;
    }
#if defined(__GNUC__) || defined(__clang__)
    __asm__ __volatile__("" : : "r"(ptr) : "memory");
#endif
}

#define bit_secure_zero bit_zeroize

#endif /* BIT_CT_H */

/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Unified portable C constant-time direct fixed-grid paraboloid sampler
 * for BiT-128: 32-bit Batcher sort, register-sliding endpoints, MODE=2
 * coarse kernel with fixed 0x80000 window, and two-slot Q90 fine repair.
 */
#ifdef BIT_BENCH_TRACE
#include "bit_bench_trace.h"
#else
#define BIT_BENCH_COUNT(counter) ((void)0)
#endif

#include "u128.h"
#include "ct.h"
#include "endian.h"
#include "parabola.h"
#include "parabola_common.h"
#include "parabola_ref_ws.h"
#include "symmetric.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

BIT_STATIC_ASSERT(BIT_MODE == 128 && BIT_DIRECT_KEYS == 897 && BIT_DIRECT_PAIRS == 896,
                  bit128_direct_params);
BIT_STATIC_ASSERT(BIT_DIRECT_DIM == BIT_PARABOLA_BLOCKS * BIT_N, direct_dim_matches);
BIT_STATIC_ASSERT((BIT_DIRECT_PAIRS % 4) == 0, direct_pairs_div_4);
BIT_STATIC_ASSERT(BIT_DIRECT_COARSE_ANGLE_BITS == 48, coarse_angle_bits_48);
BIT_STATIC_ASSERT(BIT_DIRECT_SUFFIX_BYTES == 6 && BIT_DIRECT_COIN_BYTES == 12,
                  suffix_and_coin_bytes_valid);

enum {
    DIRECT_LANES = BIT_DIRECT_NONCES,
    DIRECT_PER_LANE = BIT_DIRECT_PAIRS / DIRECT_LANES,
    DIRECT_LANE_ANGLES = DIRECT_PER_LANE * BIT_DIRECT_COARSE_ANGLE_BYTES
};

static int expand_ws(bit_direct_ref_workspace *ws, uint64_t suffix[BIT_DIRECT_REPAIR_LANES],
                     uint64_t coin[2], const uint8_t seed[BIT_MASK_SEEDBYTES], uint16_t nonce,
                     uint8_t domain)
{
    bit_xof256_state st;
    uint8_t tail[2 * BIT_DIRECT_SUFFIX_BYTES + BIT_DIRECT_COIN_BYTES];
    unsigned keys = 0;

    coin[0] = 0;
    coin[1] = 0;

    for (unsigned lane = 0; lane < DIRECT_LANES; ++lane) {
        const unsigned n = DIRECT_PER_LANE + (unsigned)(lane == 0);
        const unsigned tail_bytes =
            2u * BIT_DIRECT_SUFFIX_BYTES + ((lane == 1) ? BIT_DIRECT_COIN_BYTES : 0u);

        bit_xof256_init_dom(&st, domain, seed, BIT_MASK_SEEDBYTES, (uint16_t)(nonce + lane));

        uint8_t *hp = (uint8_t *)(ws->high + keys);
        if (bit_xof256_squeeze(&st, hp, 4u * n) != 0) {
            bit_xof256_zeroize(&st);
            bit_zeroize(tail, sizeof(tail));
            return -1;
        }
        uint8_t *lp = (uint8_t *)(ws->low + keys);
        if (bit_xof256_squeeze(&st, lp, 8u * n) != 0) {
            bit_xof256_zeroize(&st);
            bit_zeroize(tail, sizeof(tail));
            return -1;
        }
#if !(defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
        for (unsigned j = 0; j < n; ++j)
            ws->high[keys + j] = load32_le(hp + 4u * j);
        for (unsigned j = 0; j < n; ++j)
            ws->low[keys + j] = load64_le(lp + 8u * j);
#endif
        keys += n;

        if (bit_xof256_squeeze(&st, ws->packed_angles + lane * DIRECT_LANE_ANGLES,
                               DIRECT_LANE_ANGLES) != 0) {
            bit_xof256_zeroize(&st);
            bit_zeroize(tail, sizeof(tail));
            return -1;
        }

        if (bit_xof256_squeeze(&st, tail, tail_bytes) != 0) {
            bit_xof256_zeroize(&st);
            bit_zeroize(tail, sizeof(tail));
            return -1;
        }
        bit_direct_decode_tail(suffix, coin, tail, lane);
        bit_xof256_zeroize(&st);
    }

    bit_zeroize(tail, sizeof(tail));
    return 0;
}


/* --------------------------------------------------------------------------
 * 1. Sort-16 + Exact-896 Bottom-Up Odd-Even Merge + Insert 896
 *    Zero secret branches, zero secret addresses, zero partial edge cases.
 * -------------------------------------------------------------------------- */
#if defined(__riscv) && __riscv_xlen == 32
/* 6-instruction branchless RV32 comparator using only 2 temporaries (zero spills, zero mv). */
#define CT_MINMAX_REG(a, b)                                  \
    do {                                                     \
        uint32_t _sw, _d;                                    \
        __asm__(                                             \
            "sltu %2, %1, %0\n\t"                            \
            "neg  %2, %2\n\t"                                \
            "xor  %3, %0, %1\n\t"                            \
            "and  %3, %3, %2\n\t"                            \
            "xor  %0, %0, %3\n\t"                            \
            "xor  %1, %1, %3"                                \
            : "+r"(a), "+r"(b), "=&r"(_sw), "=&r"(_d));      \
    } while (0)
#else
#define CT_MINMAX_REG(a, b)                                  \
    do {                                                     \
        const uint32_t _sw = bit_ct_mask32((unsigned)((b) < (a))); \
        const uint32_t _d = ((a) ^ (b)) & _sw;               \
        (a) ^= _d;                                           \
        (b) ^= _d;                                           \
    } while (0)
#endif

/* Optimal 60-comparator 16-element Green sorting network in registers (56 blocks = 896).
 * Exhaustively verified on all 65,536 0-1 inputs by the Zero-One Principle. */
__attribute__((noinline))
static void sort16_blocks(uint32_t *high)
{
    for (unsigned base = 0; base < 896u; base += 16u) {
        uint32_t *p = high + base;
        uint32_t x0 = p[0], x1 = p[1], x2 = p[2], x3 = p[3];
        uint32_t x4 = p[4], x5 = p[5], x6 = p[6], x7 = p[7];
        uint32_t x8 = p[8], x9 = p[9], x10 = p[10], x11 = p[11];
        uint32_t x12 = p[12], x13 = p[13], x14 = p[14], x15 = p[15];
        CT_MINMAX_REG(x0, x1);   CT_MINMAX_REG(x2, x3);   CT_MINMAX_REG(x4, x5);   CT_MINMAX_REG(x6, x7);
        CT_MINMAX_REG(x8, x9);   CT_MINMAX_REG(x10, x11); CT_MINMAX_REG(x12, x13); CT_MINMAX_REG(x14, x15);
        CT_MINMAX_REG(x0, x2);   CT_MINMAX_REG(x1, x3);   CT_MINMAX_REG(x4, x6);   CT_MINMAX_REG(x5, x7);
        CT_MINMAX_REG(x8, x10);  CT_MINMAX_REG(x9, x11);  CT_MINMAX_REG(x12, x14); CT_MINMAX_REG(x13, x15);
        CT_MINMAX_REG(x0, x4);   CT_MINMAX_REG(x1, x5);   CT_MINMAX_REG(x2, x6);   CT_MINMAX_REG(x3, x7);
        CT_MINMAX_REG(x8, x12);  CT_MINMAX_REG(x9, x13);  CT_MINMAX_REG(x10, x14); CT_MINMAX_REG(x11, x15);
        CT_MINMAX_REG(x0, x8);   CT_MINMAX_REG(x1, x9);   CT_MINMAX_REG(x2, x10);  CT_MINMAX_REG(x3, x11);
        CT_MINMAX_REG(x4, x12);  CT_MINMAX_REG(x5, x13);  CT_MINMAX_REG(x6, x14);  CT_MINMAX_REG(x7, x15);
        CT_MINMAX_REG(x5, x10);  CT_MINMAX_REG(x6, x9);   CT_MINMAX_REG(x3, x12);  CT_MINMAX_REG(x13, x14);
        CT_MINMAX_REG(x7, x11);  CT_MINMAX_REG(x4, x8);   CT_MINMAX_REG(x1, x2);
        CT_MINMAX_REG(x1, x4);   CT_MINMAX_REG(x7, x13);  CT_MINMAX_REG(x2, x8);   CT_MINMAX_REG(x11, x14);
        CT_MINMAX_REG(x2, x4);   CT_MINMAX_REG(x5, x6);   CT_MINMAX_REG(x9, x10);  CT_MINMAX_REG(x11, x13);
        CT_MINMAX_REG(x3, x8);   CT_MINMAX_REG(x7, x12);
        CT_MINMAX_REG(x6, x8);   CT_MINMAX_REG(x10, x12); CT_MINMAX_REG(x3, x5);   CT_MINMAX_REG(x7, x9);
        CT_MINMAX_REG(x3, x4);   CT_MINMAX_REG(x5, x6);   CT_MINMAX_REG(x7, x8);   CT_MINMAX_REG(x9, x10);
        CT_MINMAX_REG(x11, x12); CT_MINMAX_REG(x6, x7);   CT_MINMAX_REG(x8, x9);
        p[0] = x0;   p[1] = x1;   p[2] = x2;   p[3] = x3;
        p[4] = x4;   p[5] = x5;   p[6] = x6;   p[7] = x7;
        p[8] = x8;   p[9] = x9;   p[10] = x10; p[11] = x11;
        p[12] = x12; p[13] = x13; p[14] = x14; p[15] = x15;
    }
}

/* Fused s=4, s=2, s=1 tail of Batcher odd-even merge for any len >= 16, len % 8 == 0.
 * Executes all 3 passes in 12 registers with a single load/store per element. */
__attribute__((noinline))
static void oe_merge_fused_421(uint32_t *p, unsigned len)
{
    uint32_t c0 = p[0], c1 = p[1], c2 = p[2], c3 = p[3];
    uint32_t m0 = p[4], m1 = p[5], m2 = p[6], m3 = p[7];
    uint32_t *cur = p;
    uint32_t *const stop = p + (len - 8u);

    for (; cur < stop; cur += 8) {
        uint32_t n0 = cur[8], n1 = cur[9], n2 = cur[10], n3 = cur[11];
        /* s = 4 */
        CT_MINMAX_REG(m0, n0); CT_MINMAX_REG(m1, n1);
        CT_MINMAX_REG(m2, n2); CT_MINMAX_REG(m3, n3);
        /* s = 2 */
        CT_MINMAX_REG(c2, m0); CT_MINMAX_REG(c3, m1);
        CT_MINMAX_REG(m2, n0); CT_MINMAX_REG(m3, n1);
        /* s = 1 */
        CT_MINMAX_REG(c1, c2); CT_MINMAX_REG(c3, m0);
        CT_MINMAX_REG(m1, m2); CT_MINMAX_REG(m3, n0);

        cur[0] = c0; cur[1] = c1; cur[2] = c2; cur[3] = c3;
        cur[4] = m0; cur[5] = m1; cur[6] = m2; cur[7] = m3;

        c0 = n0; c1 = n1; c2 = n2; c3 = n3;
        m0 = cur[12]; m1 = cur[13]; m2 = cur[14]; m3 = cur[15];
    }

    /* Final 8 elements [len-8 .. len-1]. */
    CT_MINMAX_REG(c2, m0); CT_MINMAX_REG(c3, m1);
    CT_MINMAX_REG(c1, c2); CT_MINMAX_REG(c3, m0); CT_MINMAX_REG(m1, m2);
    cur[0] = c0; cur[1] = c1; cur[2] = c2; cur[3] = c3;
    cur[4] = m0; cur[5] = m1; cur[6] = m2; cur[7] = m3;
}

/* Fused Stage 1 (stride = block) + Stage 2 (stride = block/2) for block >= 16.
 * Loads/stores each 4-element (or 3-element partial-tail) column once for 3 (or 2) comparators. */
__attribute__((noinline))
static void oe_merge_stage12_fused(uint32_t *blk, unsigned block, unsigned len)
{
    const unsigned h = block >> 1;
    const unsigned n1 = len - block;
    uint32_t *p0 = blk;
    uint32_t *p1 = blk + h;
    uint32_t *p2 = blk + block;
    if (n1 > h) {
        const unsigned n_full = n1 - h;
        uint32_t *p3 = blk + block + h;
        uint32_t *const stop_full = p0 + n_full;
        for (; p0 < stop_full; p0 += 2u, p1 += 2u, p2 += 2u, p3 += 2u) {
            uint32_t x0 = p0[0], x1 = p1[0], x2 = p2[0], x3 = p3[0];
            CT_MINMAX_REG(x0, x2);
            CT_MINMAX_REG(x1, x3);
            CT_MINMAX_REG(x1, x2);
            p0[0] = x0; p1[0] = x1; p2[0] = x2; p3[0] = x3;

            uint32_t y0 = p0[1], y1 = p1[1], y2 = p2[1], y3 = p3[1];
            CT_MINMAX_REG(y0, y2);
            CT_MINMAX_REG(y1, y3);
            CT_MINMAX_REG(y1, y2);
            p0[1] = y0; p1[1] = y1; p2[1] = y2; p3[1] = y3;
        }
    }
    uint32_t *const stop_tail = blk + (n1 > h ? h : n1);
    for (; p0 < stop_tail; p0 += 2u, p1 += 2u, p2 += 2u) {
        uint32_t x0 = p0[0], x1 = p1[0], x2 = p2[0];
        CT_MINMAX_REG(x0, x2);
        CT_MINMAX_REG(x1, x2);
        p0[0] = x0; p1[0] = x1; p2[0] = x2;

        uint32_t y0 = p0[1], y1 = p1[1], y2 = p2[1];
        CT_MINMAX_REG(y0, y2);
        CT_MINMAX_REG(y1, y2);
        p0[1] = y0; p1[1] = y1; p2[1] = y2;
    }
}

/* Zero-spill 2-lane streaming merge for adjacent intermediate strides (2*s2, s2),
 * s2 >= 8 (always even), len % s2 == 0. Amortizes all pointer/loop work over 2 lanes. */
__attribute__((noinline))
static void oe_merge_pair_fused(uint32_t *blk, unsigned len, unsigned s2)
{
    uint32_t *const end = blk + len;
    uint32_t *const stop4 = end - (s2 << 2);
    for (unsigned r = 0; r < s2; r += 2u) {
        uint32_t *pp = blk + s2 + r;
        uint32_t pa0 = pp[0], pa1 = pp[1];
        for (; pp < stop4; ) {
            uint32_t *p0 = pp + s2;
            uint32_t *p1 = p0 + s2;
            uint32_t *p2 = p1 + s2;
            uint32_t *p3 = p2 + s2;
            uint32_t c0 = p0[0], c1 = p1[0], c2 = p2[0], c3 = p3[0];
            CT_MINMAX_REG(c0, c2);
            CT_MINMAX_REG(c1, c3);
            CT_MINMAX_REG(pa0, c0);
            CT_MINMAX_REG(c1, c2);
            pp[0] = pa0; p0[0] = c0; p1[0] = c1; p2[0] = c2;
            pa0 = c3;

            uint32_t d0 = p0[1], d1 = p1[1], d2 = p2[1], d3 = p3[1];
            CT_MINMAX_REG(d0, d2);
            CT_MINMAX_REG(d1, d3);
            CT_MINMAX_REG(pa1, d0);
            CT_MINMAX_REG(d1, d2);
            pp[1] = pa1; p0[1] = d0; p1[1] = d1; p2[1] = d2;
            pa1 = d3;

            pp = p3;
        }
        uint32_t *p0 = pp + s2;
        if (p0 < end) {
            uint32_t c0 = p0[0], d0 = p0[1];
            uint32_t *p1 = p0 + s2;
            uint32_t *p2 = p1 + s2;
            if (p2 < end) {
                uint32_t c1 = p1[0], c2 = p2[0];
                CT_MINMAX_REG(c0, c2);
                CT_MINMAX_REG(pa0, c0);
                CT_MINMAX_REG(c1, c2);
                pp[0] = pa0; p0[0] = c0; p1[0] = c1; p2[0] = c2;

                uint32_t d1 = p1[1], d2 = p2[1];
                CT_MINMAX_REG(d0, d2);
                CT_MINMAX_REG(pa1, d0);
                CT_MINMAX_REG(d1, d2);
                pp[1] = pa1; p0[1] = d0; p1[1] = d1; p2[1] = d2;
            } else {
                CT_MINMAX_REG(pa0, c0);
                pp[0] = pa0; p0[0] = c0;
                CT_MINMAX_REG(pa1, d0);
                pp[1] = pa1; p0[1] = d0;
            }
        } else {
            pp[0] = pa0; pp[1] = pa1;
        }
    }
}

__attribute__((noinline))
static void sort_high(uint32_t high[BIT_DIRECT_WS_HIGH_LEN])
{
    /* 1. Sort all 56 blocks of 16 elements in registers (covers 0..895). */
    sort16_blocks(high);

    /* 2. Bottom-up Batcher odd-even merge over 0..895 starting at block=16. */
    for (unsigned block = 16u; block < 896u; block <<= 1) {
        const unsigned step = block << 1;
        for (unsigned base = 0; base < 896u; base += step) {
            unsigned len = 896u - base;
            if (len > step)
                len = step;
            if (len <= block)
                continue;
            uint32_t *const blk = high + base;
            oe_merge_stage12_fused(blk, block, len);
            unsigned s = block >> 2;
            for (; s >= 16u; s >>= 2)
                oe_merge_pair_fused(blk, len, s >> 1);
            if (s == 8u) {
                /* len is always a multiple of 16, so every s=8 window has exactly 8 pairs. */
                for (unsigned off = 8u; off + 8u < len; off += 16u) {
                    uint32_t *qa = blk + off;
                    uint32_t *qb = qa + 8u;
                    uint32_t a0 = qa[0], b0 = qb[0], a1 = qa[1], b1 = qb[1];
                    uint32_t a2 = qa[2], b2 = qb[2], a3 = qa[3], b3 = qb[3];
                    CT_MINMAX_REG(a0, b0); CT_MINMAX_REG(a1, b1);
                    CT_MINMAX_REG(a2, b2); CT_MINMAX_REG(a3, b3);
                    qa[0] = a0; qb[0] = b0; qa[1] = a1; qb[1] = b1;
                    qa[2] = a2; qb[2] = b2; qa[3] = a3; qb[3] = b3;
                    uint32_t a4 = qa[4], b4 = qb[4], a5 = qa[5], b5 = qb[5];
                    uint32_t a6 = qa[6], b6 = qb[6], a7 = qa[7], b7 = qb[7];
                    CT_MINMAX_REG(a4, b4); CT_MINMAX_REG(a5, b5);
                    CT_MINMAX_REG(a6, b6); CT_MINMAX_REG(a7, b7);
                    qa[4] = a4; qb[4] = b4; qa[5] = a5; qb[5] = b5;
                    qa[6] = a6; qb[6] = b6; qa[7] = a7; qb[7] = b7;
                }
            }
            oe_merge_fused_421(blk, len);
        }
    }

    /* 3. Unrolled 4x constant-time insertion of high[896] into sorted high[0..895]. */
    uint32_t v = high[896];
    for (unsigned i = 896u; i > 0u; i -= 4u) {
        uint32_t x3 = high[i - 1u], x2 = high[i - 2u], x1 = high[i - 3u], x0 = high[i - 4u];
        CT_MINMAX_REG(x3, v); high[i]      = v; v = x3;
        CT_MINMAX_REG(x2, v); high[i - 1u] = v; v = x2;
        CT_MINMAX_REG(x1, v); high[i - 2u] = v; v = x1;
        CT_MINMAX_REG(x0, v); high[i - 3u] = v; v = x0;
    }
    high[0] = v;
}

#undef CT_MINMAX_REG

static inline uint64_t load_angle48_h16(const uint8_t *p)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    uint16_t h0, h1, h2;
#if defined(__GNUC__) || defined(__clang__)
    const uint8_t *ap = (const uint8_t *)__builtin_assume_aligned(p, 2);
    memcpy(&h0, ap + 0u, 2u);
    memcpy(&h1, ap + 2u, 2u);
    memcpy(&h2, ap + 4u, 2u);
#else
    memcpy(&h0, p + 0u, 2u);
    memcpy(&h1, p + 2u, 2u);
    memcpy(&h2, p + 4u, 2u);
#endif
    const uint32_t lo = (uint32_t)h0 | ((uint32_t)h1 << 16);
    return (uint64_t)lo | ((uint64_t)h2 << 32);
#else
    return bit_direct_load_angle(p);
#endif
}


#define USE_MODE2 1
#include "candidate_two.h"

static int direct_attempt(polyvecy *y, uint64_t *norm, const uint8_t seed[BIT_MASK_SEEDBYTES],
                          uint16_t nonce, uint8_t domain, bit_direct_ref_workspace *ws){
    Evidence e={0};
    W coin[2]={0};
    int ok=-1;
    if(!expand_ws(ws,ws->suffix,coin,seed,nonce,domain)){
        ok=fixed_attempt(y,ws,coin,&e);
        *norm=e.norm;
    }
    bit_zeroize(ws->suffix,sizeof ws->suffix);
    bit_zeroize(&e,sizeof e); bit_zeroize(coin,sizeof coin);
    return ok;
}
static inline int sample_mask_ws(polyvecy *y, uint64_t *y_norm,
                                 const uint8_t seed[BIT_MASK_SEEDBYTES], uint16_t *nonce,
                                 uint8_t domain, uint16_t stride, bit_direct_ref_workspace *ws)
{
    /* The cursor always points to the first identifier of an unused group. */
    while (bit_direct_has_group(*nonce, stride)) {
        BIT_BENCH_COUNT(bit_bench_mask_attempts);
        int accept = direct_attempt(y, y_norm, seed, *nonce, domain, ws);
        if (accept < 0)
            break;
        if (bit_direct_finish_group(accept, nonce, stride))
            return 0;
    }
    return bit_direct_mask_failed(y, y_norm);
}

int bit_parabola_sample_mask_ws(polyvecy *y, uint64_t *y_norm,
                                const uint8_t seed[BIT_MASK_SEEDBYTES], uint16_t *nonce,
                                bit_direct_ref_workspace *ws)
{
    return sample_mask_ws(y, y_norm, seed, nonce, BIT_SIGN_MASK_DOMAIN, BIT_SIGN_CANDIDATE_NONCES,
                          ws);
}

int bit_parabola_sample_mask(polyvecy *y, uint64_t *y_norm,
                             const uint8_t seed[BIT_MASK_SEEDBYTES], uint16_t *nonce)
{
    bit_direct_ref_workspace *ws = (bit_direct_ref_workspace *)malloc(sizeof(*ws));
    if (ws == NULL)
        return bit_direct_mask_failed(y, y_norm);
    int rc = bit_parabola_sample_mask_ws(y, y_norm, seed, nonce, ws);
    bit_zeroize(ws, sizeof(*ws));
    free(ws);
    return rc;
}

#if BIT_MODE == 128
int bit_parabola_sample_mask_precomp(polyvecy *y, uint64_t *y_norm,
                                     const uint8_t seed[BIT_MASK_SEEDBYTES], uint16_t *nonce)
{
    bit_direct_ref_workspace *ws = (bit_direct_ref_workspace *)malloc(sizeof(*ws));
    if (ws == NULL)
        return bit_direct_mask_failed(y, y_norm);
    int rc = sample_mask_ws(y, y_norm, seed, nonce, BIT_DOM_MASK, BIT_DIRECT_NONCES, ws);
    bit_zeroize(ws, sizeof(*ws));
    free(ws);
    return rc;
}
#endif

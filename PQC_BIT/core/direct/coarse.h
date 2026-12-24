// Tier-1b RV32-optimized BiT-128 coarse kernel (zero-spill .rodata tables, shared masks, mulhsu).
#include <stdint.h>
typedef uint32_t U;
typedef uint64_t W;
#ifndef CT_STANDALONE
#include "poly.inc"
#ifdef USE_MODE2
#include "poly_m2.inc"
#endif
#endif

static inline U upper32(U a, U b) { return (U)(((W)a * b) >> 32); }
static inline U ct_lt(U a, U b) { return bit_ct_barrier_u32(a < b); }
static inline U ct_eq(U a, U b) { return bit_ct_barrier_u32(a == b); }
static inline U mask32(U bit) { return bit_ct_mask32(bit); }

static inline U mixed_high(U a, U b)
{
#if defined(__riscv) && __riscv_xlen == 32
    U x;
    __asm__("mulhsu %0, %1, %2" : "=r"(x) : "r"(a), "r"(b));
    return x;
#else
    return upper32(a, b) - (b & mask32(a >> 31));
#endif
}

static inline U pick32(U a, U b, U bit) { return a ^ ((a ^ b) & mask32(bit)); }

static inline W high64(W a, W b)
{
    U x = (U)(a >> 32), y = (U)(b >> 32);
    return (W)x * y + upper32((U)a, y) + upper32(x, (U)b);
}

static inline W high64_parts(U ah, U al, W b)
{
    U bh = (U)(b >> 32);
    return (W)ah * bh + upper32(al, bh) + upper32(ah, (U)b);
}

static inline W square64(W a)
{
    U x = (U)(a >> 32);
    return (W)x * x + 2 * (W)upper32(x, (U)a);
}

static inline U step31(U m, U r)
{
    U rr = upper32(r, r);
    U mrr = upper32(m, rr) << 2;
    return upper32(r, (3u << 30) - mrr) << 1;
}

static inline U inv31(U m)
{
    U bm = mask32(m >> 31);
    U c0 = 2715384771u ^ ((2715384771u ^ 1920066985u) & bm);
    U c1 = 2460583053u ^ ((2460583053u ^ 869947481u) & bm);
    U r = c0 - upper32(m, c1);
    return step31(m, step31(m, step31(m, r)));
}

static inline W sqrt64(W a)
{
    U m = (U)(a >> 32), r = inv31(m);
    W guess = ((W)m * r) >> 30;
    U h = (U)guess | mask32((U)(guess >> 32));
    W e = a - (W)h * h;
    U a1 = (U)(e >> 32);
    W t = (((W)mixed_high(a1, r) << 32) | (U)(a1 * r)) + upper32((U)e, r);
    W main = (W)h << 32, correction = t << 1;
    W v = main + correction;
    U overflow = ct_eq((U)(v >> 62), 0u);
    return v | (0 - (W)overflow);
}

static inline U scale_shift(U x)
{
    U a = ct_lt(x, 65536u) << 4; x <<= a;
    U b = ct_lt(x, 1u << 24) << 3; x <<= b;
    U c = ct_lt(x, 1u << 28) << 2; x <<= c;
    return ((a + b + c) >> 1) + ct_lt(x, 1u << 30);
}

static inline W shr31(W x, U j)
{
    U lo = ((U)x >> j) | ((((U)(x >> 32)) << (31u - j)) << 1);
    return ((W)((U)(x >> 32) >> j) << 32) | lo;
}

static inline W normalized(W low, U hi, U k)
{
    U lh = (U)(low >> 32);
    U a = (hi << k) | ((lh >> (31u - k)) >> 1);
    U b = (lh << k) | (((U)low >> (31u - k)) >> 1);
    return ((W)a << 32) | b;
}

#ifdef USE_MODE2
/* Contiguous .rodata table of pre-split (hi=c>>24, lo=c&0xffffff) pairs eliminates
 * all 10 prologue immediate stack spills in produce on RV32. */
static const U m2_dir_tab[24] = {
    (U)A12, (U)A10, (U)(A8 >> 24), (U)(A8 & 0xffffffu),
    (U)(A6 >> 24), (U)(A6 & 0xffffffu), (U)(A4 >> 24), (U)(A4 & 0xffffffu),
    (U)(A2 >> 24), (U)(A2 & 0xffffffu), (U)(A0 >> 24), (U)(A0 & 0xffffffu),
    (U)A13, (U)A11, (U)(A9 >> 24), (U)(A9 & 0xffffffu),
    (U)(A7 >> 24), (U)(A7 & 0xffffffu), (U)(A5 >> 24), (U)(A5 & 0xffffffu),
    (U)(A3 >> 24), (U)(A3 & 0xffffffu), (U)(A1 >> 24), (U)(A1 & 0xffffffu),
};

typedef struct { U hi, lo; } Partial;

static inline Partial step_partial_u(U chi, U clo, Partial v, U h, U l)
{
    U hi = chi - upper32(h, v.hi);
    U lo = clo - ((h * v.hi) >> 8) - upper32(l, v.hi) - mixed_high(v.lo, h);
    return (Partial){hi, lo};
}

static inline W pack_partial(Partial x)
{
    return ((W)x.hi << 32) + ((W)(int64_t)(int32_t)x.lo << 8);
}

static inline void direction(W u, W *c, W *s)
{
    const U *p = m2_dir_tab;
    W t = square64(u);
    U h = (U)(t >> 32), l = (U)t >> 8;

    U tail = p[1] - upper32(p[0], h);
    Partial x = {p[2], p[3] - upper32(tail, h)};
    x = step_partial_u(p[4], p[5], x, h, l);
    x = step_partial_u(p[6], p[7], x, h, l);
    x = step_partial_u(p[8], p[9], x, h, l);
    x = step_partial_u(p[10], p[11], x, h, l);
    *c = pack_partial(x);

    tail = p[13] - upper32(p[12], h);
    Partial y = {p[14], p[15] - upper32(tail, h)};
    y = step_partial_u(p[16], p[17], y, h, l);
    y = step_partial_u(p[18], p[19], y, h, l);
    y = step_partial_u(p[20], p[21], y, h, l);
    y = step_partial_u(p[22], p[23], y, h, l);
    *s = high64(u, pack_partial(y));
}
#else
static const W dir_poly_tab[12] = {
    P10, P8, P6, P4, P2, P0,
    P11, P9, P7, P5, P3, P1
};

static inline void direction(W u, W *c, W *s)
{
    const W *p = dir_poly_tab;
    W t = square64(u);
    U th = (U)(t >> 32), tl = (U)t;

    W x = p[0] - (W)upper32(th, (U)P12);
    x = p[1] - high64_parts(th, tl, x);
    x = p[2] - high64_parts(th, tl, x);
    x = p[3] - high64_parts(th, tl, x);
    x = p[4] - high64_parts(th, tl, x);
    *c = p[5] - high64_parts(th, tl, x);

    W y = p[6] - (W)upper32(th, (U)P13);
    y = p[7] - high64_parts(th, tl, y);
    y = p[8] - high64_parts(th, tl, y);
    y = p[9] - high64_parts(th, tl, y);
    y = p[10] - high64_parts(th, tl, y);
    y = p[11] - high64_parts(th, tl, y);
    *s = high64(u, y);
}
#endif

static inline U coord(W z, U gate, U gate2p1, U *absval, W *sq_score, int32_t *cross_term)
{
    U h = (U)(z >> 32);
    *absval = (h + 32768u) >> 16;
    U l = (U)z;
    U f = (h << 16) | (l >> 16);
#if defined(__riscv) && __riscv_xlen == 32
    W sq = (W)((int64_t)(int32_t)f * (int64_t)(int32_t)f);
    int32_t cross = (int32_t)mixed_high(f, l << 16);
    *sq_score = sq >> 16;
    *cross_term = cross >> 15;
#else
    U sign = mask32(f >> 31);
    U magnitude = (f ^ sign) - sign;
    W sq = (W)magnitude * magnitude;
    U cross = mixed_high(f, l << 16);
    *sq_score = sq >> 16;
    *cross_term = (int32_t)(cross >> 15) - (int32_t)((cross >> 31) << 17);
#endif
    U near = l + gate;
    U test = ct_eq((h + 32768u + ct_lt(near, gate)) & 65535u, 0u) & ct_lt(near, gate2p1);
    return bit_ct_barrier_u32(test);
}

static inline __attribute__((always_inline))
unsigned fixed_pair(W low, W angle, U hi, U live_mask, int16_t *dst, W *sq_sum, int32_t *cross_sum)
{
    U s = scale_shift(hi | 4u);
    W a = normalized(low, hi | (~live_mask & 4u), 2u * s);
    W root = sqrt64(a);
    U rh = (U)(root >> 32), rl = (U)root;
    U oct = (U)(angle >> 45);
    W u = ((angle ^ (0 - (W)(oct & 1u))) << 19) | (UINT64_C(1) << 18);
    W c, d;
    direction(u, &c, &d);
    U sh = s + 3u;
    W x = shr31(high64_parts(rh, rl, c), sh);
    W y = shr31(high64_parts(rh, rl, d), sh);
#ifdef FIXED_GATE_Q48
    const U gate = FIXED_GATE_Q48;
#else
    U gate = UINT32_C(0xe000) >> s;
#endif
    U gate2p1 = 2u * gate + 1u;
    W sx, sy;
    int32_t cx, cy;
    U ax, ay;
    U bx = coord(x, gate, gate2p1, &ax, &sx, &cx);
    U by = coord(y, gate, gate2p1, &ay, &sy, &cy);
    U swap = (ax ^ ay) & mask32((oct ^ (oct >> 1)) & 1u);
    U mx = mask32(((oct + 2u) >> 2) & 1u);
    U my = mask32(oct >> 2);
    dst[0] = (int16_t)(int32_t)(((ax ^ swap) ^ mx) - mx);
    dst[1] = (int16_t)(int32_t)(((ay ^ swap) ^ my) - my);
    *sq_sum += (sx + sy) & (((W)live_mask << 32) | live_mask);
    *cross_sum += (cx + cy + 2) & (int32_t)live_mask;
    return (bx | by) & live_mask & 1u;
}

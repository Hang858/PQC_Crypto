/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * BiT-128 full fixed-point integer direct paraboloid sampler
 * (ported from direct-parabola-fixed-grid-20261122 scalar backend).
 * Zero floating-point operations; portable across 64-bit hosts and
 * 32-bit RV32IMAC embedded targets; fits in a single low-RAM workspace.
 */
#ifdef BIT_BENCH_TRACE
#include "bit_bench_trace.h"
#else
#define BIT_BENCH_COUNT(counter) ((void)0)
#endif

#include "ct_audit.h"
#include "parabola.h"

#include "bit_u128.h"
#include "direct_coarse_tables.h"
#include "direct_fine_tables.h"
#include "endian.h"
#include "symmetric.h"

#include <stdlib.h>
#include <string.h>

#if BIT_N != 256 || BIT_PARABOLA_BLOCKS != 7 || BIT_PARABOLA_DIM != 1792 || BIT_SEEDBYTES != 16
#error "Direct fixed-grid paraboloid sampler requires BiT-128 parameters"
#endif

_Static_assert(DIRECT_DIM == BIT_PARABOLA_DIM && DIRECT_SEED_BYTES == BIT_SEEDBYTES,
               "the direct sampler is configured for this signing parameter set");
_Static_assert(DIRECT_GAMMA_SQ == UINT64_C(65610000),
               "the sampler and response use the same integer radius");
_Static_assert(sizeof(polyvecy) == DIRECT_DIM * sizeof(int16_t),
               "packed coefficient layout");

enum {
    LANES = 4,
    PER_LANE = DIRECT_PAIRS / LANES,
    KEY_LOW_BITS = 54,
    REPAIR_LANES = 8,
    GRID_FINE_WINDOW = 33
};

#define Q30 (UINT64_C(1) << 30)
#define Q48 (UINT64_C(1) << 48)
#define Q60 (UINT64_C(1) << 60)
#define HALF_Q64 (UINT64_C(1) << 63)

static const uint64_t angle_mask = (UINT64_C(1) << 44) - 1;

static inline uint64_t select_word(uint64_t a, uint64_t b, uint64_t keep_b)
{
    return a ^ ((a ^ b) & keep_b);
}

static inline uint64_t min_u64(uint64_t a, uint64_t b)
{
#if defined(__aarch64__) || defined(__x86_64__)
    return a < b ? a : b;
#else
    const uint64_t take_b = UINT64_C(0) - (uint64_t)(b < a);
    return a ^ ((a ^ b) & take_b);
#endif
}

static inline uint64_t max_u64(uint64_t a, uint64_t b)
{
#if defined(__aarch64__) || defined(__x86_64__)
    return a < b ? b : a;
#else
    const uint64_t take_b = UINT64_C(0) - (uint64_t)(a < b);
    return a ^ ((a ^ b) & take_b);
#endif
}

static inline uint64_t negate_u64(uint64_t x, unsigned negative)
{
    return (x ^ (UINT64_C(0) - (uint64_t)negative)) + (uint64_t)negative;
}

static inline uint64_t round_shift(uint64_t x, unsigned shift)
{
    /* Arithmetic signed right shift (standard on GCC/Clang targets). */
    return (uint64_t)((int64_t)(x + ((UINT64_C(1) << shift) >> 1)) >> shift);
}

static inline void decode_angles(const uint8_t p[11], uint64_t *a, uint64_t *b)
{
    *a = load64_le(p) & angle_mask;
    *b = load64_le(p + 3) >> 20;
}

/* Stream the four seed/nonce SHAKE256 lanes sequentially (one live XOF state
 * at a time for hardware SHA3 accelerator compatibility) with byte-for-byte
 * identical layout to the 4-way prototype. */
static int expand_ws(bit_sampler_workspace *scratch, uint64_t suffix[8], uint64_t coin[2],
                     const uint8_t seed[DIRECT_SEED_BYTES], uint16_t nonce)
{
    bit_xof256_state st;
    uint8_t *buf = scratch->aux.lane_buf;
    unsigned keys = 0;

    coin[0] = 0;
    coin[1] = 0;

    for (unsigned lane = 0; lane < LANES; ++lane) {
        const unsigned n = PER_LANE + (unsigned)(lane == 0);
        const unsigned high_bytes = 4u * n;
        const unsigned low_bytes = (KEY_LOW_BITS * n + 7u) / 8u;
        const unsigned tail_bytes = (lane == 1) ? 21u : 11u;

        bit_xof256_init(&st, seed, DIRECT_SEED_BYTES, (uint16_t)(nonce + lane));

        if (bit_xof256_squeeze(&st, buf, high_bytes) != 0) {
            bit_xof256_zeroize(&st);
            return -1;
        }
        for (unsigned j = 0; j < n; ++j)
            scratch->high[keys + j] = load32_le(buf + 4u * j);

        if (bit_xof256_squeeze(&st, buf, low_bytes) != 0) {
            bit_xof256_zeroize(&st);
            return -1;
        }
        memset(buf + low_bytes, 0, 8);
        for (unsigned j = 0; j < n; ++j) {
            const unsigned bit = KEY_LOW_BITS * j;
            const uint64_t word = load64_le(buf + bit / 8u) >> (bit % 8u);
            scratch->low[keys + j] =
                (word & ((UINT64_C(1) << KEY_LOW_BITS) - 1)) << (64u - KEY_LOW_BITS);
        }
        keys += n;

        if (bit_xof256_squeeze(&st, scratch->packed_angles + lane * DIRECT_LANE_ANGLES,
                               DIRECT_LANE_ANGLES) != 0) {
            bit_xof256_zeroize(&st);
            return -1;
        }

        if (bit_xof256_squeeze(&st, buf, tail_bytes) != 0) {
            bit_xof256_zeroize(&st);
            return -1;
        }
        decode_angles(buf, &suffix[2u * lane], &suffix[2u * lane + 1u]);
        if (lane == 1) {
            coin[0] = load64_le(buf + 11);
            coin[1] = load16_le(buf + 19);
        }
        bit_xof256_zeroize(&st);
    }

    bit_secure_zero(buf, sizeof(scratch->aux.lane_buf));
    return 0;
}

/* Constant-time bitonic sorting network on high[0..DIRECT_PAD). */
static void sort_high(uint32_t high[DIRECT_PAD])
{
    memset(high + DIRECT_KEYS, 0xff, (DIRECT_PAD - DIRECT_KEYS) * sizeof(*high));
    for (unsigned width = 2; width <= DIRECT_PAD; width <<= 1) {
        for (unsigned stride = width >> 1; stride > 0; stride >>= 1) {
            for (unsigned base = 0; base < DIRECT_PAD; base += 2u * stride) {
                const unsigned lo = base + ((base & width) ? stride : 0u);
                const unsigned hi = lo ^ stride;
                for (unsigned i = 0; i < stride; ++i) {
                    const uint32_t a = high[lo + i];
                    const uint32_t b = high[hi + i];
#if defined(__aarch64__) || defined(__x86_64__)
                    high[lo + i] = a < b ? a : b;
                    high[hi + i] = a < b ? b : a;
#else
                    const uint32_t swap = UINT32_C(0) - (uint32_t)(b < a);
                    const uint32_t diff = (a ^ b) & swap;
                    high[lo + i] = a ^ diff;
                    high[hi + i] = b ^ diff;
#endif
                }
            }
        }
    }
}

/* In-place O(N) constant-time run-endpoint reduction on low[0..DIRECT_KEYS).
 * After this pass, for every maximal equal-high run [L..R]:
 *   - low[L] == min(low[L..R]) == suffix[L]
 *   - low[R] == max(low[L..R]) == prefix[R]
 * (and for L == R, low[L] is unchanged and equals both).
 * This yields bit-exact gaps and range with zero extra array storage. */
static void order_runs_inplace(const uint32_t high[DIRECT_PAD], uint64_t low[DIRECT_KEYS])
{
    uint64_t cur_min = low[0];
    uint64_t cur_max = low[0];
    for (unsigned i = 1; i < DIRECT_KEYS; ++i) {
        const uint64_t same = bit_ct_mask64((unsigned)(high[i] == high[i - 1]));
        const uint64_t val = low[i];
        cur_min = select_word(val, min_u64(cur_min, val), same);
        cur_max = select_word(val, max_u64(cur_max, val), same);
        low[i - 1] = select_word(low[i - 1], cur_min, same);
        low[i] = cur_max;
    }
    for (unsigned i = DIRECT_KEYS - 2; i > 0; --i) {
        const unsigned k = i - 1u;
        const uint64_t prop =
            bit_ct_mask64((unsigned)((high[k] == high[k + 1]) & (high[k + 1] == high[k + 2])));
        low[k] = select_word(low[k], low[k + 1], prop);
    }
}

/* -------------------- Coarse Q60 Geometry (scalar backend) -------------------- */

static inline uint64_t mul30(uint64_t a, uint64_t b)
{
    return (a * b + Q30 / 2) >> 30;
}

static inline uint64_t mul60_coarse(uint64_t a, uint64_t b)
{
#if BIT_HAS_NATIVE_U128
    /* Removing the low-limb product gives the same truncation as AVX2. */
    const uint64_t low = (a & (Q30 - 1)) * (b & (Q30 - 1));
    return (uint64_t)(((bit_u128)a * b - low + Q60 / 2) >> 60);
#else
    /* Exact for all a, b < 2^62 (holds for every Q60 coarse operand). */
    const uint64_t a0 = a & (Q30 - 1), a1 = a >> 30;
    const uint64_t b0 = b & (Q30 - 1), b1 = b >> 30;
    const uint64_t high1 = a0 * b1 + a1 * b0 + Q30 / 2;
    return a1 * b1 + (high1 >> 30);
#endif
}

static inline uint64_t pick_four(const uint64_t row[4], uint64_t odd, uint64_t upper)
{
    return select_word(select_word(row[0], row[1], odd),
                       select_word(row[2], row[3], odd), upper);
}

static inline uint64_t inverse_seed(uint64_t m)
{
    const unsigned upper = (unsigned)(m >= 2 * Q60);
    const unsigned idx = (unsigned)(m >> (56u + upper)) & 15u;
    const uint64_t odd = bit_ct_mask64((idx >> 1) & 1u);
    const uint64_t half = bit_ct_mask64((idx >> 2) & 1u);
    const uint64_t row = bit_ct_mask64(idx >> 3);
    const uint64_t a = select_word(pick_four(grid_seeds[0], odd, half),
                                   pick_four(grid_seeds[1], odd, half), row);
    const uint64_t b = select_word(pick_four(grid_seeds[2], odd, half),
                                   pick_four(grid_seeds[3], odd, half), row);
    return (uint32_t)(select_word(a, b, bit_ct_mask64(upper)) >> (32u * (idx & 1u)));
}

static inline uint64_t radial_gain(uint32_t high, uint64_t low, unsigned shift, uint64_t active)
{
    const unsigned p = 34u - 2u * shift;
    uint64_t m = (((uint64_t)high << (64u - p)) | (low >> p)) + ((low >> (p - 1u)) & 1u);
    m -= (uint64_t)(m == 4 * Q60);
    m = select_word(Q60, m, active);
    uint64_t a30 = (m + Q30 / 2) >> 30;
    a30 -= (uint64_t)(a30 == 4 * Q30);
    uint64_t r = inverse_seed(m);
    for (unsigned i = 0; i < 2; ++i)
        r = (mul30(r, 3 * Q30 - mul30(a30, mul30(r, r))) + 1) >> 1;
    r <<= 30;
    const uint64_t gain = mul60_coarse(m, r);
    const uint64_t e = Q60 - mul60_coarse(gain, r);
    const uint64_t mag = (negate_u64(e, (unsigned)(e >> 63)) + (1u << 11)) >> 12;
    const uint64_t square = (mag * mag + (UINT64_C(1) << 35)) >> 36;
    return mul60_coarse(gain, Q60 + round_shift(e, 1) + ((3 * square + 4) >> 3));
}

static inline uint64_t horner_coarse(const uint64_t c[4], uint64_t t)
{
    return c[0] - mul60_coarse(c[1] - mul60_coarse(c[2] - mul60_coarse(c[3], t), t), t);
}

static inline uint64_t residual_square(uint64_t x)
{
    const uint64_t r = ((x + Q48 / 2) & (Q48 - 1)) - Q48 / 2;
    const uint64_t v = negate_u64(r, (unsigned)(r >> 63));
    const uint64_t low = v & ((UINT64_C(1) << 24) - 1);
    const uint64_t high = v >> 24;
    return high * high + ((2 * low * high + (UINT64_C(1) << 23)) >> 24);
}

static inline unsigned is_border(uint64_t x)
{
    const uint64_t d = (x & (Q48 - 1)) - Q48 / 2;
    return (unsigned)(negate_u64(d, (unsigned)(d >> 63)) <= (UINT64_C(1) << 19));
}

static unsigned grid_coarse_pair(uint32_t hi, uint64_t lo, uint64_t angle,
                                 int16_t *out0, int16_t *out1, uint64_t *score)
{
    const uint64_t active = bit_ct_mask64((unsigned)(hi >= 4));
    const unsigned shift = bit_ct_clz32(hi | 4u) >> 1;
    const uint64_t gain = radial_gain(hi, lo, shift, active);
    const unsigned sector = (unsigned)(angle >> 39);
    const unsigned j = sector & 7u;
    const unsigned reflected = j >> 2;
    const unsigned axis = j ^ (7u & (0u - reflected));
    const uint64_t width = UINT64_C(1) << 39;
    const uint64_t num = 2 * (angle & (width - 1)) + 1 - width;
    const unsigned sign = (unsigned)(num >> 63);
    const unsigned negative = sign ^ reflected;
    const uint64_t t = negate_u64(num, sign) << 21;
    const uint64_t t2 = mul60_coarse(t, t);
    const uint64_t c = horner_coarse(grid_cos, t2);
    const uint64_t s = mul60_coarse(t, horner_coarse(grid_sin, t2));
    const uint64_t odd = bit_ct_mask64(axis & 1u);
    const uint64_t upper = bit_ct_mask64(axis >> 1);
    const uint64_t u = mul60_coarse(pick_four(grid_center[0], odd, upper), c);
    const uint64_t v = negate_u64(mul60_coarse(pick_four(grid_center[1], odd, upper), s), negative);
    const uint64_t w = mul60_coarse(select_word(pick_four(grid_center[2], odd, upper),
                                                pick_four(grid_center[3], odd, upper),
                                                bit_ct_mask64(negative)),
                                    c + s);
    const uint64_t x0 = u - v;
    const uint64_t y0 = negate_u64(w - u - v, negative);
    const uint64_t a = mul60_coarse(x0 & ~bit_ct_mask64((unsigned)(x0 >> 63)), gain);
    const uint64_t b = mul60_coarse(y0 & ~bit_ct_mask64((unsigned)(y0 >> 63)), gain);
    const unsigned quadrant = sector >> 3;
    const uint64_t swap = bit_ct_mask64(reflected ^ (quadrant & 1u));
    const uint64_t x =
        round_shift(negate_u64(select_word(a, b, swap), ((quadrant + 1u) >> 1) & 1u), shift) &
        active;
    const uint64_t z =
        round_shift(negate_u64(select_word(b, a, swap), quadrant >> 1), shift) & active;

    *out0 = (int16_t)(int32_t)round_shift(x, 48);
    *out1 = (int16_t)(int32_t)round_shift(z, 48);
    *score = residual_square(x) + residual_square(z);
    return is_border(x) | is_border(z);
}

/* -------------------- Fine Q90 Geometry (repair backend) -------------------- */

static uint64_t equal_mask(unsigned a, unsigned b)
{
    uint64_t mask = UINT64_C(0) - (uint64_t)(a == b);
    /* Keep the compiler from turning masked table scans into branches. */
    __asm__ __volatile__("" : "+r"(mask));
    return mask;
}

static uint64_t mul60_fine(uint64_t a, uint64_t b)
{
    const uint64_t a0 = a & (Q30 - 1), a1 = a >> 30;
    const uint64_t b0 = b & (Q30 - 1), b1 = b >> 30;
    const uint64_t high1 = a0 * b1 + a1 * b0 + Q30 / 2;
    return a1 * b1 + (high1 >> 30);
}

static __attribute__((noinline)) bit_u128 mul90(bit_u128 a, bit_u128 b)
{
    const uint64_t alo = bit_u128_lo(a), ahi = bit_u128_hi(a);
    const uint64_t blo = bit_u128_lo(b), bhi = bit_u128_hi(b);
    const uint64_t a0 = alo & (Q30 - 1);
    const uint64_t a1 = (alo >> 30) & (Q30 - 1);
    const uint64_t a2 = (alo >> 60) | (ahi << 4);
    const uint64_t b0 = blo & (Q30 - 1);
    const uint64_t b1 = (blo >> 30) & (Q30 - 1);
    const uint64_t b2 = (blo >> 60) | (bhi << 4);

    /* Skip a0*b0, a0*b1 and a1*b0. Round on diagonal two. */
    const uint64_t high2 = a0 * b2 + a1 * b1 + a2 * b0 + Q30 / 2;
    const uint64_t high3 = a1 * b2 + a2 * b1 + (high2 >> 30);
    const uint64_t high4 = a2 * b2 + (high3 >> 30);
    return bit_u128_from_parts(high4 >> 34, (high4 << 30) | (high3 & (Q30 - 1)));
}

static uint64_t select_fine_seed(bit_u128 m)
{
    const uint64_t mhi = bit_u128_hi(m);
    const unsigned upper = (unsigned)(mhi >> 27);
    const unsigned index = 16u * upper + (((unsigned)(mhi >> 22) >> upper) & 15u);
    const volatile uint32_t *table = fine_seed;
    uint32_t seed = 0;
    for (unsigned i = 0; i < 32; ++i) {
        const uint32_t value = table[i];
        seed |= value & (uint32_t)equal_mask(i, index);
    }
    return seed;
}

static bit_u128 inverse_m(bit_u128 m)
{
    uint64_t r = select_fine_seed(m);
    uint64_t a30 = bit_u128_lo(bit_u128_shr_1_63(bit_u128_add_u64(m, UINT64_C(1) << 59), 60));
    uint64_t a60 = bit_u128_lo(bit_u128_shr_1_63(bit_u128_add_u64(m, Q30 / 2), 30));
    /* Rounding at a lower precision can reach exactly 4. */
    a30 -= a30 >> 32;
    a60 -= a60 >> 62;
    for (unsigned i = 0; i < 2; ++i) {
        const uint64_t p = mul30(a30, mul30(r, r));
        r = (mul30(r, 3 * Q30 - p) + 1) >> 1;
    }
    r <<= 30;
    const uint64_t p60 = mul60_fine(a60, mul60_fine(r, r));
    r = (mul60_fine(r, 3 * Q60 - p60) + 1) >> 1;

    const bit_u128 r90 = bit_u128_shl_1_63(bit_u128_from_u64(r), 30);
    const bit_u128 p90 = mul90(m, mul90(r90, r90));
    const bit_u128 three_q90 = bit_u128_from_parts(UINT64_C(3) << 26, 0);
    return bit_u128_shr_1_63(bit_u128_add_u64(mul90(r90, bit_u128_sub(three_q90, p90)), 1), 1);
}

static bit_u128 alternating(const bit_u128 *coefficient, unsigned count, bit_u128 z)
{
    bit_u128 acc = coefficient[count - 1];
    for (unsigned i = count - 1; i > 0; --i)
        acc = bit_u128_sub(coefficient[i - 1], mul90(acc, z));
    return acc;
}

static void select_rotation(unsigned axis, bit_u128 rotation[4])
{
    for (unsigned j = 0; j < 4; ++j)
        rotation[j] = bit_u128_from_u64(0);
    for (unsigned i = 0; i < 4; ++i) {
        const uint64_t word = equal_mask(i, axis);
        const bit_u128 keep = bit_u128_from_mask64(word);
        for (unsigned j = 0; j < 4; ++j) {
            const bit_u128 value = fine_rotation[i][j];
            rotation[j] = bit_u128_or(rotation[j], bit_u128_and(value, keep));
        }
    }
}

/* Apply nearest rounding toward +infinity for 1 <= shift <= 63. */
static inline bit_u128 round_magnitude_lt64(bit_u128 magnitude, unsigned negative, unsigned shift)
{
    const uint64_t bias = (UINT64_C(1) << (shift - 1u)) - (uint64_t)negative;
    return bit_u128_shr_1_63(bit_u128_add_u64(magnitude, bias), shift);
}

/* Apply nearest rounding toward +infinity for shift == 64. */
static inline int32_t round_magnitude_64(bit_u128 magnitude, unsigned negative)
{
    const uint64_t bias = HALF_Q64 - (uint64_t)negative;
    return (int32_t)bit_u128_hi(bit_u128_add_u64(magnitude, bias));
}

typedef struct {
    bit_u128 magnitude;
    unsigned negative;
} fine_coordinate;

/* Caller ensures gap is at least 4*2^64 for normalization. */
static __attribute__((noinline)) void fine_pair(bit_u128 gap, bit_u128 angle, fine_coordinate coord[2])
{
    const uint32_t gap_hi = (uint32_t)bit_u128_hi(gap);
    const unsigned exponent = (bit_ct_clz32(gap_hi) + 2u) >> 1;
    bit_u128 m = bit_u128_shr_1_63(
        bit_u128_add_u64(bit_u128_shl_1_63(gap, 2u * exponent), 32), 6);
    m = bit_u128_sub_u64(m, bit_u128_hi(m) >> 28);

    const unsigned sector = (unsigned)(bit_u128_hi(angle) >> 19);
    const bit_u128 low = bit_u128_from_parts(
        bit_u128_hi(angle) & ((UINT64_C(1) << 19) - 1), bit_u128_lo(angle));
    const bit_u128 num = bit_u128_sub(
        bit_u128_add_u64(bit_u128_shl_1_63(low, 1), 1),
        bit_u128_from_parts(UINT64_C(1) << 19, 0));
    const unsigned num_negative = (unsigned)(bit_u128_hi(num) >> 63);
    const bit_u128 t = bit_u128_shl_1_63(
        bit_u128_add_u64(bit_u128_xor(num, bit_u128_mask(num_negative)), num_negative), 7);
    const unsigned j = sector & 7u;
    const unsigned swap = j >> 2;
    const unsigned negative = num_negative ^ swap;
    const bit_u128 turn = bit_u128_mask(negative);
    const unsigned axis = j ^ (7u & (0u - swap));
    bit_u128 rot[4];
    select_rotation(axis, rot);

    const bit_u128 z = mul90(t, t);
    const bit_u128 c = alternating(fine_cos, 7, z);
    const bit_u128 s = mul90(t, alternating(fine_sin, 6, z));
    const bit_u128 u = mul90(rot[0], c);
    const bit_u128 v = mul90(rot[1], s);
    const bit_u128 rot_sel = bit_u128_xor(rot[2], bit_u128_and(bit_u128_xor(rot[2], rot[3]), turn));
    const bit_u128 w = mul90(rot_sel, bit_u128_add(c, s));
    bit_u128 x = bit_u128_add(bit_u128_sub(u, v), bit_u128_and(bit_u128_shl_1_63(v, 1), turn));
    const bit_u128 yy = bit_u128_sub(bit_u128_sub(w, u), v);
    const bit_u128 alt_y = bit_u128_sub(bit_u128_sub(u, v), w);
    bit_u128 y = bit_u128_xor(yy, bit_u128_and(bit_u128_xor(yy, alt_y), turn));
    x = bit_u128_and(x, bit_u128_not(bit_u128_mask((unsigned)(bit_u128_hi(x) >> 63))));
    y = bit_u128_and(y, bit_u128_not(bit_u128_mask((unsigned)(bit_u128_hi(y) >> 63))));
    const bit_u128 gain = mul90(m, inverse_m(m));
    x = mul90(x, gain);
    y = mul90(y, gain);

    const unsigned quadrant = sector >> 3;
    const bit_u128 flip = bit_u128_and(bit_u128_xor(x, y), bit_u128_mask(swap ^ (quadrant & 1u)));
    const unsigned x_negative = ((quadrant + 1u) >> 1) & 1u;
    const unsigned y_negative = quadrant >> 1;
    const unsigned shift = 13u + exponent;
    coord[0].magnitude = round_magnitude_lt64(bit_u128_xor(x, flip), x_negative, shift);
    coord[0].negative = x_negative;
    coord[1].magnitude = round_magnitude_lt64(bit_u128_xor(y, flip), y_negative, shift);
    coord[1].negative = y_negative;
}

static unsigned grid_fine_fixed(const uint64_t compact_lo[REPAIR_LANES],
                                const uint32_t compact_hi[REPAIR_LANES],
                                const uint64_t compact_ang[REPAIR_LANES],
                                const uint64_t suffix[REPAIR_LANES],
                                uint32_t rep_pack[REPAIR_LANES])
{
    unsigned unresolved = 0;
    for (unsigned slot = 0; slot < REPAIR_LANES; ++slot) {
        const uint32_t hi = compact_hi[slot];
        const unsigned live = (unsigned)(hi >= 4);
        /* Give empty slots a valid nonzero input for normalization. */
        const bit_u128 gap =
            bit_u128_from_parts((uint64_t)(hi | (4u & (live - 1u))), compact_lo[slot]);
        const bit_u128 angle = bit_u128_or(
            bit_u128_shl_1_63(bit_u128_from_u64(compact_ang[slot] & angle_mask), 44),
            bit_u128_from_u64(suffix[slot] & angle_mask));
        fine_coordinate coord[2];
        int16_t out[2];
        fine_pair(gap, angle, coord);
        for (unsigned k = 0; k < 2; ++k) {
            const bit_u128 mag = coord[k].magnitude;
            const unsigned negative = coord[k].negative;
            const int32_t rounded = round_magnitude_64(mag, negative);
            /* Distance from a half-integer is invariant under negation. */
            const uint64_t delta = bit_u128_lo(mag) - HALF_Q64;
            unresolved |= (unsigned)(delta + GRID_FINE_WINDOW <= 2u * GRID_FINE_WINDOW) & live;
            out[k] = (int16_t)(rounded * ((int32_t)live - 2 * (int32_t)(negative & live)));
        }
        rep_pack[slot] = ((uint32_t)(uint16_t)out[0]) | ((uint32_t)(uint16_t)out[1] << 16);
    }
    return unresolved;
}

/* -------------------- Acceptance Coin & Attempt Driver -------------------- */

static inline bit_u128 rounded_energy(bit_u128 ticks)
{
    return bit_u128_shr_1_63(
        bit_u128_add_u64(bit_u128_mul_u64(ticks, DIRECT_RADIUS2), UINT64_C(1) << 47), 48);
}

static unsigned accept_coin(uint64_t w, bit_u128 f, const uint64_t coin[2])
{
    const uint64_t a = bit_u128_lo(f), b = bit_u128_hi(f);
    const bit_u128 p0 = bit_u128_add_u64(bit_u128_mul64(coin[0], a), a);
    const bit_u128 p1 = bit_u128_add_u64(bit_u128_mul64(coin[0], b), b);
    const bit_u128 p2 = bit_u128_mul64(coin[1], a);
    const bit_u128 p3 = bit_u128_mul64(coin[1], b);
    const bit_u128 middle = bit_u128_add_u64(
        bit_u128_add_u64(bit_u128_from_u64(bit_u128_hi(p0)), bit_u128_lo(p1)),
        bit_u128_lo(p2));
    const bit_u128 high_128 = bit_u128_add_u64(
        bit_u128_add_u64(bit_u128_add_u64(p3, bit_u128_hi(p1)), bit_u128_hi(p2)),
        bit_u128_hi(middle));
    const uint64_t high = bit_u128_lo(high_128);
    /* The numerator 2*w*2^48*2^80 has only a high limb. */
    return (unsigned)(high < 2 * w) |
           ((unsigned)(high == 2 * w) & (unsigned)((bit_u128_lo(middle) | bit_u128_lo(p0)) == 0));
}

int bit_direct_attempt_ws(polyvecy *y, uint64_t *norm,
                          const uint8_t seed[DIRECT_SEED_BYTES], uint16_t nonce,
                          bit_sampler_workspace *scratch)
{
    uint64_t suffix[REPAIR_LANES];
    uint64_t coin[2];
    uint64_t compact_lo[REPAIR_LANES] = {0};
    uint32_t compact_hi[REPAIR_LANES] = {0};
    uint64_t compact_ang[REPAIR_LANES] = {0};
    uint32_t rep_pack[REPAIR_LANES] = {0};

    if (expand_ws(scratch, suffix, coin, seed, nonce) != 0) {
        bit_secure_zero(suffix, sizeof(suffix));
        bit_secure_zero(coin, sizeof(coin));
        bit_secure_zero(scratch, sizeof(*scratch));
        return -1;
    }

    uint32_t *high = scratch->high;
    uint64_t *low = scratch->low;

    sort_high(high);
    order_runs_inplace(high, low);

    unsigned overflow = 0;
    for (unsigned i = 16; i < DIRECT_KEYS; ++i)
        overflow |= (unsigned)(high[i] == high[i - 16]);
    const unsigned valid = overflow ^ 1u;
    const uint64_t retain = bit_ct_mask64(valid);

    const uint64_t first_min = low[0];
    const uint64_t last_max = low[DIRECT_PAIRS];
    const uint64_t range_lo = (last_max - first_min) & retain;
    const uint32_t range_hi =
        (high[DIRECT_PAIRS] - high[0] - (uint32_t)(last_max < first_min)) & (uint32_t)retain;
    const bit_u128 span = bit_u128_from_parts((uint64_t)range_hi, range_lo);

    bit_u128 active = bit_u128_from_u64(0);
    uint64_t residual = 0;
    unsigned repair_count = 0;
    uint64_t pair_angles[2] = {0, 0};

    for (unsigned pair = 0; pair < DIRECT_PAIRS; ++pair) {
        if ((pair & 1u) == 0) {
            decode_angles(scratch->packed_angles + 11u * (pair >> 1),
                          &pair_angles[0], &pair_angles[1]);
        }

        const uint64_t left = low[pair];
        const uint64_t right = low[pair + 1];
        const uint64_t split = bit_ct_mask64((unsigned)(high[pair + 1] != high[pair])) & retain;
        const uint64_t bot = (right - left) & split;
        const uint32_t top =
            (high[pair + 1] - high[pair] - (uint32_t)(right < left)) & (uint32_t)split;

        const uint64_t take_gap = bit_ct_mask64((unsigned)(top >= 4));
        active = bit_u128_add(
            active, bit_u128_from_parts((uint64_t)(top & (uint32_t)take_gap), bot & take_gap));

        const uint64_t angle = pair_angles[pair & 1u];
        int16_t y0, y1;
        uint64_t score;
        const unsigned flag = grid_coarse_pair(top, bot, angle, &y0, &y1, &score);
        poly *p = &y->vec[pair >> 7];
        const unsigned off = (pair & 127u) << 1;
        p->coeffs[off] = y0;
        p->coeffs[off + 1] = y1;
        residual += score;

        const uint64_t live = bit_ct_mask64(flag);
        for (unsigned slot = 0; slot < REPAIR_LANES; ++slot) {
            const uint64_t selected = live & bit_ct_mask64((unsigned)(repair_count == slot));
            compact_lo[slot] |= bot & selected;
            compact_hi[slot] |= top & (uint32_t)selected;
            compact_ang[slot] |= angle & selected;
        }
        const uint8_t keep =
            (uint8_t)(live & bit_ct_mask64((unsigned)(repair_count < REPAIR_LANES)));
        scratch->aux.ranks[pair] = (int8_t)((uint8_t)repair_count | (uint8_t)~keep);
        repair_count += flag;
    }

    const unsigned uncertain =
        grid_fine_fixed(compact_lo, compact_hi, compact_ang, suffix, rep_pack);

    uint64_t n = 0;
    for (unsigned pair = 0; pair < DIRECT_PAIRS; ++pair) {
        const unsigned rank = (unsigned)(uint8_t)scratch->aux.ranks[pair];
        poly *p = &y->vec[pair >> 7];
        const unsigned off = (pair & 127u) << 1;
        const uint32_t original =
            ((uint32_t)(uint16_t)p->coeffs[off]) | ((uint32_t)(uint16_t)p->coeffs[off + 1] << 16);
        uint32_t out_pack = original & bit_ct_mask32((unsigned)(rank >= REPAIR_LANES));
        for (unsigned slot = 0; slot < REPAIR_LANES; ++slot)
            out_pack |= rep_pack[slot] & bit_ct_mask32((unsigned)(rank == slot));
        const int16_t a = (int16_t)(uint16_t)out_pack;
        const int16_t b = (int16_t)(uint16_t)(out_pack >> 16);
        p->coeffs[off] = a;
        p->coeffs[off + 1] = b;
        n += (uint32_t)((int32_t)a * a + (int32_t)b * b);
    }

    *norm = n;
    const unsigned inside = (unsigned)(n < DIRECT_GAMMA_SQ);
    const uint64_t w = (DIRECT_GAMMA_SQ - n) & bit_ct_mask64(inside);
    const uint64_t cap = (uint64_t)(DIRECT_DIM / 4) << 48;
    residual += bit_u128_lo(rounded_energy(bit_u128_sub(span, active)));
    residual -= (residual - cap) & bit_ct_mask64((unsigned)(residual > cap));
    const bit_u128 full_span = bit_u128_from_parts(UINT64_C(1) << 32, 0);
    const bit_u128 q = rounded_energy(bit_u128_sub(full_span, span));
    const bit_u128 w_q48 = bit_u128_shl_1_63(bit_u128_from_u64(w), 48);
    const bit_u128 rhs = bit_u128_shl_1_63(bit_u128_add_u64(w_q48, cap - residual), 1);
    const bit_u128 f = bit_u128_max(q, rhs);
    const unsigned accept = valid & (unsigned)(repair_count <= REPAIR_LANES) &
                            (uncertain ^ 1u) & inside & accept_coin(w, f, coin);

    bit_secure_zero(suffix, sizeof(suffix));
    bit_secure_zero(coin, sizeof(coin));
    bit_secure_zero(compact_lo, sizeof(compact_lo));
    bit_secure_zero(compact_hi, sizeof(compact_hi));
    bit_secure_zero(compact_ang, sizeof(compact_ang));
    bit_secure_zero(rep_pack, sizeof(rep_pack));
    bit_secure_zero(pair_angles, sizeof(pair_angles));
    bit_secure_zero(scratch, sizeof(*scratch));
    return (int)accept;
}

int bit_direct_sample_mask_ws(polyvecy *y, uint64_t *norm,
                              const uint8_t seed[DIRECT_SEED_BYTES], uint16_t *nonce,
                              bit_sampler_workspace *scratch)
{
    while (*nonce <= UINT16_MAX - DIRECT_NONCES) {
        BIT_BENCH_COUNT(bit_bench_mask_attempts);
        int accept = bit_direct_attempt_ws(y, norm, seed, *nonce, scratch);
        if (accept < 0) {
            bit_secure_zero(y, sizeof(*y));
            *norm = 0;
            return -1;
        }
        *nonce = (uint16_t)(*nonce + DIRECT_NONCES);
        BIT_CT_DECLASSIFY(&accept, sizeof(accept));
        if (accept)
            return 0;
    }
    bit_secure_zero(y, sizeof(*y));
    *norm = 0;
    bit_secure_zero(scratch, sizeof(*scratch));
    return -1;
}

int bit_direct_sample_mask(polyvecy *y, uint64_t *norm,
                           const uint8_t seed[DIRECT_SEED_BYTES], uint16_t *nonce)
{
    bit_sampler_workspace *scratch = malloc(sizeof(*scratch));
    if (scratch == NULL)
        return -1;
    int rc = bit_direct_sample_mask_ws(y, norm, seed, nonce, scratch);
    bit_secure_zero(scratch, sizeof(*scratch));
    free(scratch);
    return rc;
}

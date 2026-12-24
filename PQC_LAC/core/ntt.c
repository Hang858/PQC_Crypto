/*
Copyright (c) 2026 Yu Zhang.
Organization: State Key Laboratory of Cyberspace Security Defense,Institute of Information Engineering, CAS
              School of Cyber Security, University of Chinese Academy of Sciences  
File Description: Implements NTT arithmetic routines for the reference POLARLAC instance.
*/

#include <string.h>
#include "ntt.h"
#include "operator_interface.h"
#ifdef LAC_HW_NTT
#include "lac_ntt.h"
#endif

#if RL_KEM_Q == 257
enum {
    OP_N = 256,
    LANES = RL_KEM_N / OP_N,
    OP_LEVELS_LEFT = 1,
    OP_ROOT_COUNT = 2,
    OP_R16 = 1,             /* 2^16 mod q, reference radix */
    OP_R32 = 1,             /* 2^32 mod q, OP radix */
    OP_INV_Q = -16711935,    /* q^(-1) mod 2^32 */
    OP_INV_N = 255           /* R32 * R16 / 128 mod q */
};

_Static_assert(RL_KEM_Q == 257 && POLARLAC_NTT_BLOCK == 2 * LANES,
               "These OP roots are for q = 257");
_Static_assert((uint32_t)OP_INV_Q * RL_KEM_Q == 1U &&
               OP_R16 == 65536 % RL_KEM_Q && OP_R32 == OP_R16 * OP_R16 % RL_KEM_Q &&
               128 * OP_INV_N % RL_KEM_Q == OP_R32 * OP_R16 % RL_KEM_Q,
               "Invalid OP normalization constants");

/* Convert the reference f/fn roots to the OP radix by multiplying by
 * R16 modulo q. The PC driver copies 512 words but uses stride 128 for
 * k=1. Padding is zero. fn[127] is included in OP_INV_N separately. */
static const int32_t omega[OP_ROOT_COUNT * OP_N] = {
    /* f[j], 1 <= j < 128, in OP radix. */
      0, 241,  64,   4, 249, 128,   2, 225, 136, 137, 223,  30, 197, 189,  15,  17,
     81, 246,  44,  67, 123,  88, 162, 235, 222,  46,  73, 117,  23, 146, 187,  92,
      9, 113,  62,  36, 185, 124,  18, 226, 196, 205, 208,  13, 231, 159, 135, 153,
    215, 158, 139,  89,  79,  21, 173,  59, 199, 157, 143,  25, 207,  29, 141,  57,
      3, 209, 192,  12, 233, 127,   6, 161, 151, 154, 155,  90,  77,  53,  45,  51,
    243, 224, 132, 201, 112,   7, 229, 191, 152, 138, 219,  94,  69, 181,  47,  19,
     27,  82, 186, 108,  41, 115,  54, 164,  74, 101, 110,  39, 179, 220, 148, 202,
    131, 217, 160,  10, 237,  63,   5, 177,  83, 214, 172,  75, 107,  87, 166, 171,
    /* Index 128+h+i uses fn[128-2*h+i], h = 64,32,...,1 and 0 <= i < h. */
      0,  16, 253, 193,  32, 255, 129,   8, 240, 242,  68,  60, 227,  34, 120, 121,
    165,  70, 111, 234, 140, 184, 211,  35,  22,  95, 169, 134, 190, 213,  11, 176,
    200, 116, 228,  50, 232, 114, 100,  58, 198,  84, 236, 178, 168, 118,  99,  42,
    104, 122,  98,  26, 244,  49,  52,  61,  31, 239, 133,  72, 221, 195, 144, 248,
     86,  91, 170, 150, 182,  85,  43, 174,  80, 252, 194,  20, 247,  97,  40, 126,
     55, 109,  37,  78, 218, 147, 156, 183,  93, 203, 142, 216, 149,  71, 175, 230,
    238, 210,  76, 188, 163,  38, 119, 105,  66,  28, 250, 145,  56, 125,  33,  14,
    206, 212, 204, 180, 167, 102, 103, 106,  96, 251, 130,  24, 245,  65,  48, 254,
};

#else
enum {
    OP_N = 256,
    LANES = RL_KEM_N / OP_N,
    OP_LEVELS_LEFT = 1,
    OP_ROOT_COUNT = 2,
    OP_R16 = 171,             /* 2^16 mod q, reference radix */
    OP_R32 = 19,             /* 2^32 mod q, OP radix */
    OP_INV_Q = -452395775,    /* q^(-1) mod 2^32 */
    OP_INV_N = 500           /* R32 * R16 / 128 mod q */
};

_Static_assert(RL_KEM_N == 1024 && RL_KEM_Q == 769 && POLARLAC_NTT_BLOCK == 2 * LANES,
               "These OP roots are for POLARLAC-512 only");
_Static_assert((uint32_t)OP_INV_Q * RL_KEM_Q == 1U &&
               OP_R16 == 65536 % RL_KEM_Q && OP_R32 == OP_R16 * OP_R16 % RL_KEM_Q &&
               128 * OP_INV_N % RL_KEM_Q == OP_R32 * OP_R16 % RL_KEM_Q,
               "Invalid OP normalization constants");

/* Convert the reference f/fn roots to the OP radix by multiplying by
 * R16 modulo q. The PC driver copies 512 words but uses stride 128 for
 * k=1. Padding is zero. fn[127] is included in OP_INV_N separately. */
static const int32_t omega[OP_ROOT_COUNT * OP_N] = {
    /* f[j], 1 <= j < 128, in OP radix. */
      0, 409, 760, 211, 277, 256, 314, 243, 393, 527, 340, 317, 387, 155, 100,  48,
     77, 160,   4, 248, 475, 228, 544, 661, 338, 193, 447,  30, 597, 102,  41, 235,
    529, 500, 397,   6, 427, 328, 162,  47,  95, 507, 724, 286, 616, 511,  32, 446,
    363, 205, 678, 510, 152, 196, 697, 150, 385,  31,  20, 471,  68, 371, 413, 229,
    681, 696, 325, 156, 336,  69, 367, 453, 163, 109, 368, 515, 636, 213,  63,  61,
    210, 716, 710, 187, 107, 482, 435,  55,  13,  37, 520, 711, 230, 418, 741, 571,
    464, 315, 104, 296,  46, 545, 302, 268, 329, 404,  87,  11, 142, 345, 297, 727,
    221, 629, 381, 552,  65, 185, 293, 479, 281, 504, 474, 166, 535, 103, 637, 275,
    /* Index 128+h+i uses fn[128-2*h+i], h = 64,32,...,1 and 0 <= i < h. */
      0, 360, 558,   9, 526, 455, 513, 492, 721, 669, 614, 382, 452, 429, 242, 376,
    534, 728, 667, 172, 739, 322, 576, 431, 108, 225, 541, 294, 521, 765, 609, 692,
    540, 356, 398, 701, 298, 749, 738, 384, 619,  72, 573, 617, 259,  91, 564, 406,
    323, 737, 258, 153, 483,  45, 262, 674, 722, 607, 441, 342, 763, 372, 269, 240,
    494, 132, 666, 234, 603, 295, 265, 488, 290, 476, 584, 704, 217, 388, 140, 548,
     42, 472, 424, 627, 758, 682, 365, 440, 501, 467, 224, 723, 473, 665, 454, 305,
    198,  28, 351, 539,  58, 249, 732, 756, 714, 334, 287, 662, 582,  59,  53, 559,
    708, 706, 556, 133, 254, 401, 660, 606, 316, 402, 700, 433, 613, 444,  73,  88,
};

#endif

/* The PC backend owns one parameter set. All lanes use the same roots. */
static int ntt_ready;

int polarlac_ntt_init(void)
{
    ntt_ready = OP_ntt256_init(omega, OP_ROOT_COUNT, RL_KEM_Q, OP_INV_Q,
                               OP_INV_N, OP_LEVELS_LEFT) == OP_SUCCESS;
    return ntt_ready ? 0 : -1;
}

/* Every transform distance is a multiple of LANES. Each residue class
 * c = lane (mod LANES) is an independent seven-stage, 256-point NTT.
 * Only frequency-domain data uses the NGCC F permutation. */
static void unpack_f_lane(int32_t *dst, const int16_t *src, unsigned lane)
{
    for (unsigned j = 0; j < OP_N; ++j) {
        dst[j] = rl_kem_mod_q(src[polarlac_f_index(LANES * j + lane)]);
    }
}

int mq_poly_ntt(int16_t *a)
{
    int32_t in[OP_N], out[OP_N];
    int16_t result[RL_KEM_N];

    if (!ntt_ready && polarlac_ntt_init() != 0) {
        return -1;
    }
    for (unsigned lane = 0; lane < LANES; ++lane) {
        for (unsigned j = 0; j < OP_N; ++j) {
            in[j] = rl_kem_mod_q(a[LANES * j + lane]);
        }
        if (OP_ntt256(out, in, 0) != OP_SUCCESS) {
            return -1;
        }
        for (unsigned j = 0; j < OP_N; ++j) {
            result[polarlac_f_index(LANES * j + lane)] = (int16_t)out[j];
        }
    }
    memcpy(a, result, sizeof result);
    return 0;
}

int mq_poly_intt(int16_t *a)
{
    int32_t in[OP_N], out[OP_N];
    int16_t result[RL_KEM_N];

    if (!ntt_ready && polarlac_ntt_init() != 0) {
        return -1;
    }
    for (unsigned lane = 0; lane < LANES; ++lane) {
        unpack_f_lane(in, a, lane);
        if (OP_intt256(out, in, 1) != OP_SUCCESS) {
            return -1;
        }
        for (unsigned j = 0; j < OP_N; ++j) {
            result[LANES * j + lane] = (int16_t)out[j];
        }
    }
    memcpy(a, result, sizeof result);
    return 0;
}

/* A block has B = 2*LANES coefficients with X^B = zeta. With Y = X^LANES,
 * each lane contains a pair (a_i, a_{i+LANES}) and Y^2 = zeta. OP_cwm
 * multiplies these pairs across all 128 blocks. Shift each product by
 * X^(i+j). Only its high term can cross the block boundary.
 *
 * OP returns a product scaled by 1/R32. REDC16(product * R32) restores
 * the reference 1/R16 scale. For a wrap, omega already holds zeta*R32.
 */
static void accumulate_pairs(int16_t *sum, const int32_t *product, unsigned shift)
{
    const unsigned high = (shift + LANES) % POLARLAC_NTT_BLOCK;

    for (unsigned block = 0; block < OP_N / 2; ++block) {
        const unsigned base = block * POLARLAC_NTT_BLOCK;
        int32_t high_factor = OP_R32;
        if (shift >= LANES) {
            high_factor = omega[64 + block / 2];
            if (block & 1U) {
                high_factor = -high_factor;
            }
        }
        sum[base + shift] += rl_kem_montgomery_reduce(product[2 * block] * OP_R32);
        sum[base + high] += rl_kem_montgomery_reduce(product[2 * block + 1] * high_factor);
    }
}

int mq_poly_pointwise_mul(int16_t *r, const int16_t *a, const int16_t *b)
{
    int32_t x[OP_N], y[OP_N], product[OP_N];
    /* Each sum contains LANES signed reduced terms, bounded by LANES*q. */
    int16_t sum[RL_KEM_N] = {0};

    if (!ntt_ready && polarlac_ntt_init() != 0) {
        return -1;
    }
#if defined(LAC_HW_NTT) && RL_KEM_N > 256
    // Keep all B lanes in RAM1. Accumulate the last result while PWM7 runs.
    for (unsigned j = 0; j < LANES; ++j) {
        unpack_f_lane(y, b, j);
        if (lac_load_lane(j + 1, y)) return -1;
    }
    unsigned previous = 0;
    for (unsigned i = 0; i < LANES; ++i) {
        unpack_f_lane(x, a, i);
        if (lac_load_lane(0, x)) return -1;
        for (unsigned j = 0; j < LANES; ++j) {
            if (lac_start_product(j + 1)) return -1;
            if (i || j) accumulate_pairs(sum, product, previous);
            if (lac_finish_product(product)) return -1;
            previous = i + j;
        }
    }
    accumulate_pairs(sum, product, previous);
#else
    for (unsigned i = 0; i < LANES; ++i) {
        unpack_f_lane(x, a, i);
        for (unsigned j = 0; j < LANES; ++j) {
            unpack_f_lane(y, b, j);
            if (OP_cwm(product, x, y, OP_N, RL_KEM_Q, OP_LEVELS_LEFT) != OP_SUCCESS) {
                return -1;
            }
            accumulate_pairs(sum, product, i + j);
        }
    }
#endif
    for (unsigned c = 0; c < RL_KEM_N; ++c) {
        r[polarlac_f_index(c)] = rl_kem_mod_q(sum[c]);
    }
    return 0;
}

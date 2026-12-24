/*
 * Copyright (c) 2026 Hang Zhang.
 * Constant-time integer bimodal response rejection for BiT-128, BiT-256, and BiT-512.
 * Uses exact BIT_SECURITY_BITS-bit branchless multiply-compare Bernoulli sampling.
 */
#include "u128.h"
#include "ct.h"
#include "endian.h"
#include "parabola.h"
#include "symmetric.h"
#if BIT_BACKEND_AVX2
#include <immintrin.h>
#endif

BIT_STATIC_ASSERT((BIT_SECURITY_BITS % 64) == 0 &&
                      BIT_RESPONSE_COIN_BYTES + 1 <= BIT_XOF256_STREAM_BLOCKBYTES,
                  resp_coin_fits_one_block);

static inline int bit_gauss_response_bernoulli(const uint8_t coin[BIT_RESPONSE_COIN_BYTES],
                                               uint64_t num, uint64_t den)
{
    uint64_t carry = den;
    uint64_t tail_or = 0;
    for (unsigned k = 0; k < BIT_RESPONSE_COIN_BYTES / 8; ++k) {
        const uint64_t limb = load64_le(coin + 8u * k);
        const bit_u128 prod = bit_u128_add_u64(bit_u128_mul64(limb, den), carry);
        tail_or |= bit_u128_lo(prod);
        carry = bit_u128_hi(prod);
    }

    const uint32_t accept =
        bit_ct_lt_u64(carry, num) | (bit_ct_eq_u64(carry, num) & bit_ct_eq_u64(tail_or, 0));
    int reject = 1 - (int)accept;
    BIT_CT_DECLASSIFY(&reject, sizeof(reject));
    return reject;
}

int bit_parabola_reject_response(polyvecy *y, uint64_t y_norm,
                                const poly *c0, const polyvecl *c_s, const polyveck *c_e,
                                const uint8_t coin[BIT_RESPONSE_COIN_BYTES])
{
    const poly *v[BIT_PARABOLA_BLOCKS] = {c0, &c_s->vec[0], &c_s->vec[1], &c_s->vec[2],
                                          &c_e->vec[0], &c_e->vec[1], &c_e->vec[2]};
    int64_t b = 0;
    int64_t d = 0;

#if BIT_BACKEND_AVX2 && BIT_MODE != 512
    __m256i sq_acc = _mm256_setzero_si256();
    __m256i prod_acc = _mm256_setzero_si256();
    for (int i = 0; i < BIT_PARABOLA_BLOCKS; ++i) {
        int16_t *yc = y->vec[i].coeffs;
        const int16_t *vc = v[i]->coeffs;
        for (int j = 0; j < BIT_N; j += 16) {
            const __m256i yv = _mm256_loadu_si256((const __m256i *)(yc + j));
            const __m256i vv = _mm256_loadu_si256((const __m256i *)(vc + j));
            _mm256_storeu_si256((__m256i *)(yc + j), _mm256_add_epi16(yv, vv));
            const __m256i sq32 = _mm256_madd_epi16(vv, vv);
            const __m256i pr32 = _mm256_madd_epi16(yv, vv);
            const __m256i sq_lo = _mm256_cvtepi32_epi64(_mm256_castsi256_si128(sq32));
            const __m256i sq_hi = _mm256_cvtepi32_epi64(_mm256_extracti128_si256(sq32, 1));
            const __m256i pr_lo = _mm256_cvtepi32_epi64(_mm256_castsi256_si128(pr32));
            const __m256i pr_hi = _mm256_cvtepi32_epi64(_mm256_extracti128_si256(pr32, 1));
            sq_acc = _mm256_add_epi64(sq_acc, _mm256_add_epi64(sq_lo, sq_hi));
            prod_acc = _mm256_add_epi64(prod_acc, _mm256_add_epi64(pr_lo, pr_hi));
        }
    }
    int64_t sq_lanes[4], pr_lanes[4];
    _mm256_storeu_si256((__m256i *)sq_lanes, sq_acc);
    _mm256_storeu_si256((__m256i *)pr_lanes, prod_acc);
    b = sq_lanes[0] + sq_lanes[1] + sq_lanes[2] + sq_lanes[3];
    d = pr_lanes[0] + pr_lanes[1] + pr_lanes[2] + pr_lanes[3];
    bit_zeroize(sq_lanes, sizeof(sq_lanes));
    bit_zeroize(pr_lanes, sizeof(pr_lanes));
#elif BIT_BACKEND_AVX2 && BIT_MODE == 512
    __m256i sq_acc = _mm256_setzero_si256();
    __m256i prod_acc = _mm256_setzero_si256();
    for (int i = 0; i < BIT_PARABOLA_BLOCKS; ++i) {
        int32_t *yc = y->vec[i].coeffs;
        const int32_t *vc = v[i]->coeffs;
        for (int j = 0; j < BIT_N; j += 8) {
            const __m256i yv = _mm256_loadu_si256((const __m256i *)(yc + j));
            const __m256i vv = _mm256_loadu_si256((const __m256i *)(vc + j));
            _mm256_storeu_si256((__m256i *)(yc + j), _mm256_add_epi32(yv, vv));
            const __m256i y_odd = _mm256_srli_epi64(yv, 32);
            const __m256i v_odd = _mm256_srli_epi64(vv, 32);
            sq_acc = _mm256_add_epi64(
                sq_acc, _mm256_add_epi64(_mm256_mul_epi32(vv, vv), _mm256_mul_epi32(v_odd, v_odd)));
            prod_acc = _mm256_add_epi64(
                prod_acc,
                _mm256_add_epi64(_mm256_mul_epi32(yv, vv), _mm256_mul_epi32(y_odd, v_odd)));
        }
    }
    int64_t sq_lanes[4], pr_lanes[4];
    _mm256_storeu_si256((__m256i *)sq_lanes, sq_acc);
    _mm256_storeu_si256((__m256i *)pr_lanes, prod_acc);
    b = sq_lanes[0] + sq_lanes[1] + sq_lanes[2] + sq_lanes[3];
    d = pr_lanes[0] + pr_lanes[1] + pr_lanes[2] + pr_lanes[3];
    bit_zeroize(sq_lanes, sizeof(sq_lanes));
    bit_zeroize(pr_lanes, sizeof(pr_lanes));
#elif BIT_MODE == 128
    /* For BiT-128: |v_j| <= BIT_TAU (30), |y_j| <= BIT_GAMMA1 (< 10000), 1792 entries:
     *   sum v_j^2 <= 1792 * 900 = 1.61e6 << INT32_MAX,
     *   |sum y_j*v_j| <= 1792 * 30 * BIT_GAMMA1 < 6e8 << INT32_MAX. */
    BIT_STATIC_ASSERT((uint64_t)BIT_PARABOLA_BLOCKS * BIT_N * BIT_TAU * BIT_GAMMA1 <
                          (UINT64_C(1) << 31),
                      bit128_response_dot_fits_i32);
    int32_t b32 = 0;
    int32_t d32 = 0;
    for (int i = 0; i < BIT_PARABOLA_BLOCKS; ++i) {
        poly_coeff_t *yc = y->vec[i].coeffs;
        const poly_coeff_t *vc = v[i]->coeffs;
        for (int j = 0; j < BIT_N; ++j) {
            const int32_t yj = yc[j];
            const int32_t vj = vc[j];
            b32 += vj * vj;
            d32 += yj * vj;
            yc[j] = (poly_coeff_t)(yj + vj);
        }
    }
    b = (int64_t)b32;
    d = (int64_t)d32;
#else
    for (int i = 0; i < BIT_PARABOLA_BLOCKS; ++i) {
        for (int j = 0; j < BIT_N; ++j) {
            const int32_t yj = y->vec[i].coeffs[j];
            const int32_t vj = v[i]->coeffs[j];
            /* 32x32->64 widening multiply avoids 64x64 __muldi3 on 32-bit MCUs. */
            b += (int64_t)vj * vj;
            d += (int64_t)yj * vj;
            y->vec[i].coeffs[j] = (poly_coeff_t)(yj + vj);
        }
    }
#endif

    const int64_t radius2 = (int64_t)BIT_DIRECT_GAMMA_SQ;
    const int64_t target_radius2 = radius2 - (int64_t)BIT_PARABOLA_BETA2;
    const int64_t mask_norm2 = (int64_t)y_norm;
    const int64_t z_norm2 = mask_norm2 + b + 2 * d;
    const int64_t plus_norm2 = mask_norm2 + 4 * (b + d);

    const int64_t minus_weight = radius2 - mask_norm2;
    const int64_t plus_weight = radius2 - plus_norm2;
    const uint32_t minus_pos =
        (((uint32_t)((uint64_t)minus_weight >> 63)) ^ 1u) &
        (bit_ct_eq_u64((uint64_t)minus_weight, 0u) ^ 1u);
    const uint32_t plus_pos =
        (((uint32_t)((uint64_t)plus_weight >> 63)) ^ 1u) &
        (bit_ct_eq_u64((uint64_t)plus_weight, 0u) ^ 1u);
    uint64_t den = ((uint64_t)minus_weight & bit_ct_mask64(minus_pos)) +
                   ((uint64_t)plus_weight & bit_ct_mask64(plus_pos));
    den |= (uint64_t)bit_ct_eq_u64(den, 0u);
    const uint32_t valid = bit_ct_le_u64((uint64_t)b, (uint64_t)BIT_PARABOLA_BETA2) &
                           bit_ct_lt_u64((uint64_t)z_norm2, (uint64_t)target_radius2);
    const uint64_t num = 2 * ((uint64_t)(target_radius2 - z_norm2) & bit_ct_mask64(valid));
    return bit_gauss_response_bernoulli(coin, num, den);
}

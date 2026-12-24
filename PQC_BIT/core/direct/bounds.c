/*
 * Copyright (c) 2026 Hang Zhang.
 * Constant-time L_inf, L_2, and non-zero-mod-q bounds verification.
 */
#include "bounds.h"
#include "u128.h"
#if BIT_BACKEND_AVX2
#include <immintrin.h>
#endif

#if BIT_BACKEND_AVX2 && BIT_MODE != 512
static inline int check_signature_bounds_with_limit(const polyvecm1 *z1, const polyveck *h,
                                                    int32_t coeff_bound)
{
    const __m256i response_bound = _mm256_set1_epi16((int16_t)coeff_bound);
    const __m256i hint_bound = _mm256_set1_epi16(BIT_H_INF);
    const __m256i hint_lower = _mm256_set1_epi16(-BIT_H_INF);
    const __m256i zero = _mm256_setzero_si256();
    const __m256i all_ones = _mm256_cmpeq_epi16(zero, zero);
    __m256i reject = _mm256_setzero_si256();
    __m256i nonzero_mod_q = _mm256_setzero_si256();
    __m256i hint_norm = _mm256_setzero_si256();
    __m256i response_norm = _mm256_setzero_si256();

    for (int i = 0; i < BIT_L + 1; i++) {
        for (int j = 0; j < BIT_N; j += 16) {
            __m256i v = _mm256_loadu_si256((const __m256i *)&z1->vec[i].coeffs[j]);
            __m256i squares = _mm256_madd_epi16(v, v);
            response_norm = _mm256_add_epi64(response_norm,
                _mm256_add_epi64(_mm256_unpacklo_epi32(squares, zero),
                                 _mm256_unpackhi_epi32(squares, zero)));
            __m256i sign = _mm256_srai_epi16(v, 15);
            __m256i abs_v = _mm256_sub_epi16(_mm256_xor_si256(v, sign), sign);
            __m256i zero_residue = _mm256_cmpeq_epi16(abs_v, zero);
            for (int k = 1; k <= coeff_bound / BIT_Q; k++) {
                __m256i multiple = _mm256_set1_epi16((int16_t)(k * BIT_Q));
                zero_residue = _mm256_or_si256(zero_residue,
                    _mm256_cmpeq_epi16(abs_v, multiple));
            }
            nonzero_mod_q =
                _mm256_or_si256(nonzero_mod_q, _mm256_andnot_si256(zero_residue, all_ones));
            reject =
                _mm256_or_si256(reject, _mm256_or_si256(_mm256_cmpgt_epi16(abs_v, response_bound),
                                                        _mm256_cmpgt_epi16(zero, abs_v)));
        }
    }

    for (int i = 0; i < BIT_K; i++) {
        for (int j = 0; j < BIT_N; j += 16) {
            __m256i v = _mm256_loadu_si256((const __m256i *)&h->vec[i].coeffs[j]);
            reject = _mm256_or_si256(reject, _mm256_or_si256(_mm256_cmpgt_epi16(hint_lower, v),
                                                             _mm256_cmpgt_epi16(v, hint_bound)));
            __m256i limited = _mm256_min_epi16(_mm256_max_epi16(v, hint_lower), hint_bound);
            hint_norm = _mm256_add_epi32(hint_norm, _mm256_madd_epi16(limited, limited));
        }
    }

    uint64_t response_norm_lanes[4];
    uint64_t response_norm_sq = 0;
    _mm256_storeu_si256((__m256i *)response_norm_lanes, response_norm);
    for (int i = 0; i < 4; i++)
        response_norm_sq += response_norm_lanes[i];

    uint32_t hint_norm_lanes[8];
    uint32_t hint_norm_sq = 0;
    _mm256_storeu_si256((__m256i *)hint_norm_lanes, hint_norm);
    for (int i = 0; i < 8; i++)
        hint_norm_sq += hint_norm_lanes[i];

    uint32_t reject_flag = (uint32_t)!_mm256_testz_si256(reject, reject);
    reject_flag |= (uint32_t)_mm256_testz_si256(nonzero_mod_q, nonzero_mod_q);
    reject_flag |= (uint32_t)(hint_norm_sq > BIT_H_L2_BOUND_SQ);
    reject_flag |= (uint32_t)(response_norm_sq +
        (uint64_t)BIT_GAMMA2 * BIT_GAMMA2 * hint_norm_sq > BIT_SIGNATURE_L2_BOUND_SQ);
    return (int)reject_flag;
}
#else
static inline int check_signature_bounds_with_limit(const polyvecm1 *z1, const polyveck *h,
                                                    int32_t coeff_bound)
{
    uint32_t reject = 0, nonzero = 0, hint_norm_sq = 0;
    uint64_t response_norm_sq = 0;
#if BIT_MODE == 128
    /* For BiT-128: BIT_RESPONSE_COEFF_BOUND = 8099 (Sign) and BIT_VERIFY_RESPONSE_COEFF_BOUND
     * = 3840 (Verify). A 64-coeff block sums to at most 64 * 8099^2 = 4,198,003,264 < 2^32,
     * eliminating 64-bit mulhu/carry inside the hot inner loop for BOTH Sign and Verify. */
    BIT_STATIC_ASSERT((BIT_N % 64) == 0 &&
                          (uint64_t)64U * BIT_RESPONSE_COEFF_BOUND * BIT_RESPONSE_COEFF_BOUND <=
                              UINT32_MAX,
                      bit128_bounds_block64_fits_u32);
    for (int i = 0; i < BIT_L + 1; i++) {
        for (int blk = 0; blk < BIT_N; blk += 64) {
            uint32_t blk_norm = 0;
            for (int j = 0; j < 64; j++) {
                int32_t value = z1->vec[i].coeffs[blk + j];
                uint32_t bits = (uint32_t)value;
                uint32_t sign = bits >> 31;
                uint32_t magnitude = (bits ^ (0U - sign)) + sign;
                uint32_t valid = magnitude <= (uint32_t)coeff_bound;
                uint32_t limited = magnitude & (0U - valid);
                reject |= valid ^ 1U;
                blk_norm += limited * limited;
                uint32_t residue_nonzero = magnitude != 0;
                for (uint32_t k = 1; k <= (uint32_t)coeff_bound / BIT_Q; k++)
                    residue_nonzero &= magnitude != k * BIT_Q;
                nonzero |= residue_nonzero;
            }
            response_norm_sq += (uint64_t)blk_norm;
        }
    }
#else
    for (int i = 0; i < BIT_L + 1; i++) {
        for (int j = 0; j < BIT_N; j++) {
            int32_t value = z1->vec[i].coeffs[j];
            uint32_t bits = (uint32_t)value;
            uint32_t sign = bits >> 31;
            uint32_t magnitude = (bits ^ (0U - sign)) + sign;
            uint32_t valid = magnitude <= (uint32_t)coeff_bound;
            uint32_t limited = magnitude & (0U - valid);
            reject |= valid ^ 1U;
            response_norm_sq += (uint64_t)limited * limited;
            uint32_t residue_nonzero = magnitude != 0;
            for (uint32_t k = 1; k <= (uint32_t)coeff_bound / BIT_Q; k++)
                residue_nonzero &= magnitude != k * BIT_Q;
            nonzero |= residue_nonzero;
        }
    }
#endif
    for (int i = 0; i < BIT_K; i++) {
        for (int j = 0; j < BIT_N; j++) {
            uint32_t bits = (uint32_t)h->vec[i].coeffs[j];
            uint32_t sign = bits >> 31;
            uint32_t magnitude = (bits ^ (0U - sign)) + sign;
            uint32_t valid = magnitude <= BIT_H_INF;
            uint32_t limited = magnitude & (0U - valid);
            reject |= valid ^ 1U;
            hint_norm_sq += limited * limited;
        }
    }
    reject |= hint_norm_sq > BIT_H_L2_BOUND_SQ;
    reject |= nonzero == 0;
    {
        const uint64_t total_norm_sq =
            response_norm_sq + (uint64_t)BIT_GAMMA2 * BIT_GAMMA2 * hint_norm_sq;
        reject |= bit_ct_lt_u64(BIT_SIGNATURE_L2_BOUND_SQ, total_norm_sq);
    }
    return reject != 0;
}
#endif

int check_signature_bounds(const polyvecm1 *z1, const polyveck *h)
{
    return check_signature_bounds_with_limit(z1, h, BIT_RESPONSE_COEFF_BOUND);
}

int check_signature_verification_bounds(const polyvecm1 *z1, const polyveck *h)
{
    return check_signature_bounds_with_limit(z1, h, BIT_VERIFY_RESPONSE_COEFF_BOUND);
}

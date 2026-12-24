/*
 * Copyright (c) 2026 Hang Zhang.
 * Integer bimodal response rejection adapted for portable 32/64-bit targets.
 */
#ifndef BIT_GAUSSIAN_INTEGER_RESPONSE_H
#define BIT_GAUSSIAN_INTEGER_RESPONSE_H

#include "bit_u128.h"
#include "endian.h"
#include "polyvec.h"
#include "symmetric.h"

#if BIT_N != 256 || BIT_L != 3 || BIT_K != 3 || BIT_SECURITY_BITS != 128
#error "Integer response rejection requires BiT-128"
#endif

static inline int bit_gauss_response_bernoulli(const uint8_t *seed, uint16_t *nonce,
                                               uint64_t num, uint64_t den)
{
    uint8_t bytes[16];
    if (*nonce == UINT16_MAX)
        return -1;
    uint16_t n = (*nonce)++;
    int status = bit_xof256_nonce(bytes, sizeof(bytes), seed, BIT_SEEDBYTES, n);
    if (status != 0) {
        bit_secure_zero(bytes, sizeof(bytes));
        return -1;
    }
    /* Keep the original order of the four little-endian 32-bit draws.
     * Equivalently, accept when (uniform + 1) * den <= num * 2^128. */
    uint64_t hi = ((uint64_t)load32_le(bytes) << 32) | load32_le(bytes + 4);
    uint64_t lo = ((uint64_t)load32_le(bytes + 8) << 32) | load32_le(bytes + 12);
    bit_secure_zero(bytes, sizeof(bytes));

    bit_u128 lower = bit_u128_add_u64(bit_u128_mul64(lo, den), den);
    bit_u128 upper = bit_u128_add_u64(bit_u128_mul64(hi, den), bit_u128_hi(lower));
    uint64_t head = bit_u128_hi(upper);
    uint64_t tail = bit_u128_lo(lower) | bit_u128_lo(upper);
    uint64_t accept = (uint64_t)(head < num) | ((uint64_t)(head == num) & (uint64_t)(tail == 0));
    return 1 - (int)accept;
}

/* y_norm is the squared norm of y in integer coefficient units. With
 * |y[j]| <= BIT_GAMMA1, a ternary secret and its weight-BIT_TAU signed
 * challenge give |v[j]| <= BIT_TAU even before the beta bound. Thus
 * |y[j]+v[j]| <= 8130 and the sums of absolute y[j]*v[j] and v[j]^2
 * are at most 435456000 and 1612800, respectively. Both accumulators
 * fit in signed 32 bits. */
static inline int bit_gauss_integer_reject_response(polyvecy *y, uint64_t y_norm,
                                                    const poly *c0, const polyvecl *c_s,
                                                    const polyveck *c_e, const uint8_t *seed,
                                                    uint16_t *nonce)
{
    const poly *v[] = {c0, &c_s->vec[0], &c_s->vec[1], &c_s->vec[2],
                       &c_e->vec[0], &c_e->vec[1], &c_e->vec[2]};
    int32_t squares = 0, products = 0;

    for (int i = 0; i < BIT_PARABOLA_BLOCKS; ++i) {
        for (int j = 0; j < BIT_N; ++j) {
            int32_t yj = y->vec[i].coeffs[j];
            int32_t vj = v[i]->coeffs[j];
            squares += vj * vj;
            products += yj * vj;
            y->vec[i].coeffs[j] = (int16_t)(yj + vj);
        }
    }

    const int64_t b = squares;
    const int64_t d = products;
    const int64_t radius2 = INT64_C(1) * BIT_GAMMA1 * BIT_GAMMA1;
    const int64_t target_radius2 = radius2 - (int64_t)BIT_PARABOLA_BETA2;
    const int64_t mask_norm2 = (int64_t)y_norm;
    const int64_t z_norm2 = mask_norm2 + b + 2 * d;
    const int64_t plus_norm2 = mask_norm2 + 4 * (b + d);

    /* The source weights of z-v and z+v are clipped after summing
     * over the entire vector. Sample one Bernoulli even at probability 0 or 1. */
    const int64_t minus_weight = radius2 - mask_norm2;
    const int64_t plus_weight = radius2 - plus_norm2;
    uint64_t den = ((uint64_t)minus_weight & (UINT64_C(0) - (uint64_t)(minus_weight > 0))) +
                   ((uint64_t)plus_weight & (UINT64_C(0) - (uint64_t)(plus_weight > 0)));
    den |= (uint64_t)(den == 0);
    const uint64_t valid = (uint64_t)(b <= (int64_t)BIT_PARABOLA_BETA2) &
                           (uint64_t)(z_norm2 < target_radius2);
    const uint64_t num = 2 * ((uint64_t)(target_radius2 - z_norm2) & (UINT64_C(0) - valid));
    return bit_gauss_response_bernoulli(seed, nonce, num, den);
}

#endif

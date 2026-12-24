/*
 * Copyright (c) 2026 Hang Zhang.
 * Shared stream parsing and acceptance for the fixed-grid paraboloid sampler.
 */
#ifndef BIT_INTERNAL_PARABOLA_COMMON_H
#define BIT_INTERNAL_PARABOLA_COMMON_H

#include "ct.h"
#include "endian.h"
#include "parabola.h"
#include "parabola_fine.h"

static inline uint64_t bit_direct_load_angle(const uint8_t *p)
{
#if BIT_DIRECT_COARSE_ANGLE_BITS == 48
    return load48_le(p);
#else
    return load48_le(p) | ((uint64_t)p[6] << 48);
#endif
}

static inline void bit_direct_decode_tail(uint64_t suffix[BIT_DIRECT_REPAIR_LANES],
                                          uint64_t coin[2], const uint8_t *tail, unsigned lane)
{
    const uint64_t suffix_mask = (UINT64_C(1) << BIT_DIRECT_SUFFIX_BITS) - 1;
    suffix[2u * lane] = load48_le(tail) & suffix_mask;
    suffix[2u * lane + 1u] = load48_le(tail + BIT_DIRECT_SUFFIX_BYTES) & suffix_mask;
    if (lane == 1) {
        coin[0] = load64_le(tail + 2u * BIT_DIRECT_SUFFIX_BYTES);
        coin[1] = load32_le(tail + 2u * BIT_DIRECT_SUFFIX_BYTES + 8u);
    }
}

static inline int bit_direct_accept(uint64_t norm, uint64_t residual, bit_u128 span,
                                    bit_u128 active, unsigned repair_count, unsigned uncertain,
                                    unsigned valid, const uint64_t coin[2])
{
    const unsigned inside = (unsigned)bit_ct_lt_u64(norm, BIT_DIRECT_GAMMA_SQ);
    const uint64_t w = (BIT_DIRECT_GAMMA_SQ - norm) & bit_ct_mask64(inside);
    const uint64_t cap = (uint64_t)(BIT_DIRECT_DIM / 4) << 48;
    residual += bit_u128_lo(bit_direct_rounded_energy(bit_u128_sub(span, active),
                                                      BIT_DIRECT_RADIUS2));
    residual -= (residual - cap) & bit_ct_mask64((unsigned)bit_ct_lt_u64(cap, residual));
    const bit_u128 full_span = bit_u128_from_parts(UINT64_C(1) << 32, 0);
    const bit_u128 q = bit_direct_rounded_energy(bit_u128_sub(full_span, span),
                                                 BIT_DIRECT_RADIUS2);
    const bit_u128 w_q48 = bit_u128_shl_1_63(bit_u128_from_u64(w), 48);
    const bit_u128 rhs = bit_u128_shl_1_63(bit_u128_add_u64(w_q48, cap - residual), 1);
    const bit_u128 f = bit_u128_max(q, rhs);
    const unsigned accept = valid & (unsigned)(repair_count <= BIT_DIRECT_REPAIR_LANES) &
                            (uncertain ^ 1u) & inside & bit_direct_accept_coin96(w, f, coin);
    /* Keep the decision branchless until the caller declassifies it. */
    return (int)bit_ct_barrier_u32(accept);
}

static inline int bit_direct_has_group(uint16_t nonce, uint16_t stride)
{
    return nonce <= UINT16_MAX - stride;
}

static inline int bit_direct_finish_group(int accept, uint16_t *nonce, uint16_t stride)
{
    /* A completed attempt advances to the next group even when it is rejected. */
    *nonce = (uint16_t)(*nonce + stride);
    BIT_CT_DECLASSIFY(&accept, sizeof(accept));
    return accept;
}

static inline int bit_direct_mask_failed(polyvecy *y, uint64_t *norm)
{
    bit_zeroize(y, sizeof(*y));
    *norm = 0;
    return -1;
}

#endif /* BIT_INTERNAL_PARABOLA_COMMON_H */

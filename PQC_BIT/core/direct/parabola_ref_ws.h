/*
 * Copyright (c) 2026 Hang Zhang.
 * Exposes portable C paraboloid sampler workspace so sign_core.c can union it
 * with disjoint post-mask temporaries, saving MCU RAM/stack.
 */
#ifndef BIT_BACKEND_REF_PARABOLA_WS_H
#define BIT_BACKEND_REF_PARABOLA_WS_H

#include <stdint.h>
#include "poly.h"

#define BIT_DIRECT_WS_HIGH_LEN BIT_DIRECT_KEYS

typedef struct {
    uint32_t high[BIT_DIRECT_WS_HIGH_LEN];
    uint64_t low[BIT_DIRECT_KEYS];
    uint8_t packed_angles[BIT_DIRECT_PAIRS * BIT_DIRECT_COARSE_ANGLE_BYTES];
    uint64_t suffix[BIT_DIRECT_REPAIR_LANES];
} bit_direct_ref_workspace;

#define bit_parabola_sample_mask_ws BIT_NAMESPACE(parabola_sample_mask_ws)
int bit_parabola_sample_mask_ws(polyvecy *y, uint64_t *y_norm,
                                const uint8_t seed[BIT_MASK_SEEDBYTES], uint16_t *nonce,
                                bit_direct_ref_workspace *ws);

#endif /* BIT_BACKEND_REF_PARABOLA_WS_H */

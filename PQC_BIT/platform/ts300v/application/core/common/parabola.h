/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Full fixed-point integer direct paraboloid sampler (direct-parabola-fixed-grid).
 */
#ifndef PARABOLA_H
#define PARABOLA_H

#include <stdint.h>
#include "params.h"
#include "polyvec.h"

enum {
    DIRECT_PAIRS = BIT_PARABOLA_DIM / 2,
    DIRECT_KEYS = DIRECT_PAIRS + 1,
    DIRECT_PAD = 1024,
    DIRECT_DIM = BIT_PARABOLA_DIM,
    DIRECT_SEED_BYTES = BIT_SEEDBYTES,
    DIRECT_NONCES = 4,
    DIRECT_LANE_ANGLES = (DIRECT_PAIRS / 8) * 11
};

#define DIRECT_GAMMA_SQ (UINT64_C(1) * BIT_GAMMA1 * BIT_GAMMA1)
#define DIRECT_RADIUS2 (DIRECT_GAMMA_SQ + DIRECT_DIM / 4)

/* Low-RAM single-workspace scratch for the direct fixed-grid sampler.
 * Reused across attempts and overlaid with signing work buffers in sign.c. */
typedef struct {
    uint32_t high[DIRECT_PAD];
    uint64_t low[DIRECT_KEYS];
    uint8_t packed_angles[4 * DIRECT_LANE_ANGLES];
    union {
        uint8_t lane_buf[1528];
        int8_t ranks[DIRECT_PAIRS];
    } aux;
} bit_sampler_workspace;

/* Execute one 4-nonce direct fixed-grid attempt.
 * Returns 1 if accepted, 0 if rejected, or -1 on hash/XOF OP failure. */
int bit_direct_attempt_ws(polyvecy *y, uint64_t *norm,
                          const uint8_t seed[DIRECT_SEED_BYTES], uint16_t nonce,
                          bit_sampler_workspace *scratch);

/* Sample an integer mask and its exact squared norm using caller-provided
 * workspace. Returns 0 on acceptance or -1 on nonce exhaustion / OP error. */
int bit_direct_sample_mask_ws(polyvecy *y, uint64_t *norm,
                              const uint8_t seed[DIRECT_SEED_BYTES], uint16_t *nonce,
                              bit_sampler_workspace *scratch);

/* Standalone helper allocating and wiping its own workspace. */
int bit_direct_sample_mask(polyvecy *y, uint64_t *norm,
                           const uint8_t seed[DIRECT_SEED_BYTES], uint16_t *nonce);

#endif

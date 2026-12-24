/* Copyright (c) 2026 Hang Zhang. */

#ifndef BIT_SAMPLE_H
#define BIT_SAMPLE_H
#include "polyvec.h"
#include "parabola.h"

/* Return -1 on nonce exhaustion or OP error; otherwise sample an integer mask
 * and its exact squared norm directly from the fixed-grid paraboloid sampler. */
int polyvecy_sample_mask(polyvecy *y, uint64_t *norm, const uint8_t *seed, uint16_t *nonce);
int polyvecy_sample_mask_ws(polyvecy *y, uint64_t *norm, const uint8_t *seed,
                            uint16_t *nonce, bit_sampler_workspace *scratch);

/* Return nonzero if coefficient, hint, joint L2 or nonzero-residue checks fail.
 * The joint response includes z0; equality at the squared radius is accepted. */
int check_signature_bounds(const polyvecm1 *z1, const polyveck *h);
/* Verification requires the original response to be centered modulo q. */
int check_signature_verification_bounds(const polyvecm1 *z1, const polyveck *h);
#endif

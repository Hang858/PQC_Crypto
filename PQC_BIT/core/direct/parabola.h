/*
 * Copyright (c) 2026 Hang Zhang.
 * Direct fixed-grid paraboloid mask sampler & bimodal integer response rejection.
 */
#ifndef BIT_INTERNAL_PARABOLA_H
#define BIT_INTERNAL_PARABOLA_H

#include <stdint.h>
#include "poly.h"

#define BIT_RESPONSE_COIN_BYTES (BIT_SECURITY_BITS / 8)

#if BIT_USE_SHAKE
/* A signing candidate reserves four mask lanes and one stream for response controls. */
#define BIT_SIGN_MASK_DOMAIN BIT_DOM_SIGN_STREAM
#define BIT_SIGN_CANDIDATE_NONCES (BIT_DIRECT_NONCES + 1)
#else
#define BIT_SIGN_MASK_DOMAIN BIT_DOM_MASK
#define BIT_SIGN_CANDIDATE_NONCES BIT_DIRECT_NONCES
#endif

#define bit_parabola_sample_mask     BIT_NAMESPACE(parabola_sample_mask)
#define bit_parabola_reject_response BIT_NAMESPACE(parabola_reject_response)

int bit_parabola_sample_mask(polyvecy *y, uint64_t *y_norm,
                             const uint8_t seed[BIT_MASK_SEEDBYTES], uint16_t *nonce);

#if BIT_MODE == 128 && BIT_BACKEND_REF
#define bit_parabola_sample_mask_precomp BIT_NAMESPACE(parabola_sample_mask_precomp)
int bit_parabola_sample_mask_precomp(polyvecy *y, uint64_t *y_norm,
                                    const uint8_t seed[BIT_MASK_SEEDBYTES], uint16_t *nonce);
#endif

int bit_parabola_reject_response(polyvecy *y, uint64_t y_norm, const poly *c0,
                                const polyvecl *c_s, const polyveck *c_e,
                                const uint8_t coin[BIT_RESPONSE_COIN_BYTES]);

#endif /* BIT_INTERNAL_PARABOLA_H */

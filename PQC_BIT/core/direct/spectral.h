/*
 * Copyright (c) 2026 Hang Zhang.
 * Constant-time KeyGen spectral norm bound filter.
 */
#ifndef BIT_INTERNAL_SPECTRAL_H
#define BIT_INTERNAL_SPECTRAL_H

#include <stdint.h>
#include "poly.h"

#define bit_keygen_spectral_bound_sq BIT_NAMESPACE(keygen_spectral_bound_sq)
uint64_t bit_keygen_spectral_bound_sq(const polyvecl *s_0, const polyveck *e);

#endif /* BIT_INTERNAL_SPECTRAL_H */

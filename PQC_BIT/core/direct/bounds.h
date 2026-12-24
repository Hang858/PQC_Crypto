/*
 * Copyright (c) 2026 Hang Zhang.
 * Constant-time signature & verification norm bounds checks.
 */
#ifndef BIT_INTERNAL_BOUNDS_H
#define BIT_INTERNAL_BOUNDS_H

#include "poly.h"

#define check_signature_bounds              BIT_NAMESPACE(check_signature_bounds)
#define check_signature_verification_bounds BIT_NAMESPACE(check_signature_verification_bounds)

int check_signature_bounds(const polyvecm1 *z1, const polyveck *h);
int check_signature_verification_bounds(const polyvecm1 *z1, const polyveck *h);

#endif /* BIT_INTERNAL_BOUNDS_H */

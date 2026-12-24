#ifndef MLDSA65_ROUNDING_H
#define MLDSA65_ROUNDING_H

#include <stdint.h>
#include "rounding_def.h"

extern struct RoundingFunctions const mldsa65_rounding_funcs;

int32_t mldsa65_power2round(int32_t *a0, int32_t a);
int32_t mldsa65_decompose(int32_t *a0, int32_t a);
uint32_t mldsa65_make_hint(int32_t a0, int32_t a1);
int32_t mldsa65_use_hint(int32_t a, uint32_t hint);

#endif

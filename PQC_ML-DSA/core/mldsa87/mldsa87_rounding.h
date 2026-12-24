#ifndef MLDSA87_ROUNDING_H
#define MLDSA87_ROUNDING_H

#include <stdint.h>
#include "rounding_def.h"

extern struct RoundingFunctions const mldsa87_rounding_funcs;

int32_t mldsa87_power2round(int32_t *a0, int32_t a);
int32_t mldsa87_decompose(int32_t *a0, int32_t a);
uint32_t mldsa87_make_hint(int32_t a0, int32_t a1);
int32_t mldsa87_use_hint(int32_t a, uint32_t hint);

#endif

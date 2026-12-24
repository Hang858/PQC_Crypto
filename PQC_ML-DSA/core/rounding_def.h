#ifndef MLDSA_ROUNDING_DEF_H
#define MLDSA_ROUNDING_DEF_H

#include <stdint.h>

struct RoundingFunctions {
    int32_t (*power2round)(int32_t *a0, int32_t a);
    int32_t (*decompose)(int32_t *a0, int32_t a);
    uint32_t (*make_hint)(int32_t a0, int32_t a1);
    int32_t (*use_hint)(int32_t a, uint32_t hint);
};
#endif

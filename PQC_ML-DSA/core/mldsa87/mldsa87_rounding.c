#include <stdint.h>
#include "params.h"
#include "rounding.h"
#include "mldsa87_rounding.h"

#if ENABLE_MLDSA_87
struct RoundingFunctions const mldsa87_rounding_funcs = {
    .power2round    = mldsa87_power2round,
    .decompose      = mldsa87_decompose,
    .make_hint      = mldsa87_make_hint,
    .use_hint       = mldsa87_use_hint
};

int32_t mldsa87_power2round(int32_t *a0, int32_t a) {
    return mldsa_power2round_inline(a0, a);
}

int32_t mldsa87_decompose(int32_t *a0, int32_t a) {
    return mldsa_decompose_32_inline(a0, a);
}

uint32_t mldsa87_make_hint(int32_t a0, int32_t a1) {
    return mldsa_make_hint_ct(a0, a1, MLDSA_GAMMA2_32);
}

int32_t mldsa87_use_hint(int32_t a, uint32_t hint) {
    return mldsa_use_hint_32_inline(a, hint);
}
#endif

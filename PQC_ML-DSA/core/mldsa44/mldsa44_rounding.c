#include <stdint.h>
#include "params.h"
#include "rounding.h"
#include "mldsa44_rounding.h"
#include "mldsa.h"

#if ENABLE_MLDSA_44
struct RoundingFunctions const mldsa44_rounding_funcs = {
    .power2round    = mldsa44_power2round,
    .decompose      = mldsa44_decompose,
    .make_hint      = mldsa44_make_hint,
    .use_hint       = mldsa44_use_hint
};

int32_t mldsa44_power2round(int32_t *a0, int32_t a) {
    return mldsa_power2round_inline(a0, a);
}

int32_t mldsa44_decompose(int32_t *a0, int32_t a) {
    return mldsa_decompose_88_inline(a0, a);
}

uint32_t mldsa44_make_hint(int32_t a0, int32_t a1) {
    return mldsa_make_hint_ct(a0, a1, MLDSA_GAMMA2_88);
}

int32_t mldsa44_use_hint(int32_t a, uint32_t hint) {
    return mldsa_use_hint_88_inline(a, hint);
}
#endif

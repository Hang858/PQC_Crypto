
#include <stdint.h>
#include "params.h"
#include "rounding_def.h"
#include "mldsa44_rounding.h"
#include "mldsa65_rounding.h"
#include "mldsa87_rounding.h"

struct RoundingFunctions const* roundingfuncs[] = { 
#if ENABLE_MLDSA_44
    &mldsa44_rounding_funcs, 
#endif
#if ENABLE_MLDSA_65
    &mldsa65_rounding_funcs, 
#endif
#if ENABLE_MLDSA_87
    &mldsa87_rounding_funcs 
#endif
};
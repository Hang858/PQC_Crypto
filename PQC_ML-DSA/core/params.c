#include "mldsa.h"
#include "params_def.h"
#include "mldsa44_params.h"
#include "mldsa65_params.h"
#include "mldsa87_params.h"

struct Params const* params_list[] = { 
#if ENABLE_MLDSA_44
    &mldsa44_params, 
#endif
#if ENABLE_MLDSA_65
    &mldsa65_params, 
#endif
#if ENABLE_MLDSA_87
    &mldsa87_params 
#endif
};

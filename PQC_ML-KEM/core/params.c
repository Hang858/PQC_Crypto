#include "mlkem.h"
#include "params_def.h"
#include "mlkem512_params.h"
#include "mlkem768_params.h"
#include "mlkem1024_params.h"

struct Params const* params_list[] = { 
#if ENABLE_MLKEM_512
    &mlkem512_params, 
#endif
#if ENABLE_MLKEM_768
    &mlkem768_params, 
#endif
#if ENABLE_MLKEM_1024
    &mlkem1024_params 
#endif
};
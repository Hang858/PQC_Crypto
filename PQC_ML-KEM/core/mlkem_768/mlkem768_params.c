#include "params_def.h"
#include "mlkem768_params.h"
#include "mlkem.h"

#if ENABLE_MLKEM_768
struct Params const mlkem768_params = {
    .KYBER_K = MLKEM768_KYBER_K,
    .KYBER_ETA1 = MLKEM768_KYBER_ETA1,
    .KYBER_POLYCOMPRESSEDBYTES = MLKEM768_KYBER_POLYCOMPRESSEDBYTES,
    .KYBER_POLYVECCOMPRESSEDBYTES = MLKEM768_KYBER_POLYVECCOMPRESSEDBYTES
};
#endif

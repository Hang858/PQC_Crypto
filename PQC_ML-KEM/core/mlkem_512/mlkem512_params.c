#include "params_def.h"
#include "mlkem512_params.h"
#include "mlkem.h"

#if ENABLE_MLKEM_512
struct Params const mlkem512_params = {
    .KYBER_K = MLKEM512_KYBER_K,
    .KYBER_ETA1 = MLKEM512_KYBER_ETA1,
    .KYBER_POLYCOMPRESSEDBYTES = MLKEM512_KYBER_POLYCOMPRESSEDBYTES,
    .KYBER_POLYVECCOMPRESSEDBYTES = MLKEM512_KYBER_POLYVECCOMPRESSEDBYTES
};
#endif

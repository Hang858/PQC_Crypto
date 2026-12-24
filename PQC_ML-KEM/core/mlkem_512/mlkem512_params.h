#ifndef MLKEM512_PARAMS_H
#define MLKEM512_PARAMS_H

#include "params_def.h"

#define MLKEM512_KYBER_K 2
#define MLKEM512_KYBER_ETA1 3
#define MLKEM512_KYBER_POLYCOMPRESSEDBYTES    128
#define MLKEM512_KYBER_POLYVECCOMPRESSEDBYTES (MLKEM512_KYBER_K * 320)

extern struct Params const mlkem512_params;

#endif

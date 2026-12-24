#ifndef MLKEM768_PARAMS_H
#define MLKEM768_PARAMS_H

#include "params_def.h"

#define MLKEM768_KYBER_K 3
#define MLKEM768_KYBER_ETA1 2
#define MLKEM768_KYBER_POLYCOMPRESSEDBYTES    128
#define MLKEM768_KYBER_POLYVECCOMPRESSEDBYTES (MLKEM768_KYBER_K * 320)

extern struct Params const mlkem768_params;

#endif

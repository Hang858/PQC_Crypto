#ifndef MLKEM1024_PARAMS_H
#define MLKEM1024_PARAMS_H

#include "params_def.h"

#define MLKEM1024_KYBER_K 4
#define MLKEM1024_KYBER_ETA1 2
#define MLKEM1024_KYBER_POLYCOMPRESSEDBYTES    160
#define MLKEM1024_KYBER_POLYVECCOMPRESSEDBYTES (MLKEM1024_KYBER_K * 352)

extern struct Params const mlkem1024_params;

#endif

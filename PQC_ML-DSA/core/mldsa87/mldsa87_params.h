#ifndef MLDSA87_PARAMS_H
#define MLDSA87_PARAMS_H

#include "params_def.h"
#include "mldsa.h"

#define MLDSA87_K 8
#define MLDSA87_L 7
#define MLDSA87_ETA 2
#define MLDSA87_TAU 60
#define MLDSA87_BETA 120
#define MLDSA87_GAMMA1 (1 << 19)
#define MLDSA87_Q 8380417
#define MLDSA87_GAMMA2 ((MLDSA87_Q-1)/32)
#define MLDSA87_OMEGA 75
#define MLDSA87_CTILDEBYTES 64

#define MLDSA87_POLYZ_PACKEDBYTES   640
#define MLDSA87_POLYW1_PACKEDBYTES  128
#define MLDSA87_POLYETA_PACKEDBYTES  96

extern struct Params const mldsa87_params;

#endif

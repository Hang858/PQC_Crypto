#ifndef MLDSA65_PARAMS_H
#define MLDSA65_PARAMS_H

#include "params_def.h"
#include "mldsa.h"

#define MLDSA65_K 6
#define MLDSA65_L 5
#define MLDSA65_ETA 4
#define MLDSA65_TAU 49
#define MLDSA65_BETA 196
#define MLDSA65_GAMMA1 (1 << 19)
#define MLDSA65_Q 8380417
#define MLDSA65_GAMMA2 ((MLDSA65_Q-1)/32)
#define MLDSA65_OMEGA 55
#define MLDSA65_CTILDEBYTES 48

#define MLDSA65_POLYZ_PACKEDBYTES   640
#define MLDSA65_POLYW1_PACKEDBYTES  128
#define MLDSA65_POLYETA_PACKEDBYTES  128

extern struct Params const mldsa65_params;
#endif

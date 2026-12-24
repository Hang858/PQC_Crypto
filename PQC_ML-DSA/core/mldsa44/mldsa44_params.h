#ifndef MLDSA44_PARAMS_H
#define MLDSA44_PARAMS_H

#include "params_def.h"

#define MLDSA44_K 4
#define MLDSA44_L 4
#define MLDSA44_ETA 2
#define MLDSA44_TAU 39
#define MLDSA44_BETA 78
#define MLDSA44_GAMMA1 (1 << 17)
#define MLDSA44_Q 8380417
#define MLDSA44_GAMMA2 ((MLDSA44_Q-1)/88)
#define MLDSA44_OMEGA 80
#define MLDSA44_CTILDEBYTES 32

#define MLDSA44_POLYZ_PACKEDBYTES   576
#define MLDSA44_POLYW1_PACKEDBYTES  192
#define MLDSA44_POLYETA_PACKEDBYTES  96

extern struct Params const mldsa44_params;

#endif

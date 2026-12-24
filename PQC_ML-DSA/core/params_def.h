#ifndef PARAMS_DEF_H
#define PARAMS_DEF_H

#include <stdint.h>

struct Params {
        const uint32_t K;
        const uint32_t L;
        const uint32_t ETA;
        const uint32_t TAU;
        const uint32_t BETA;
        const uint32_t GAMMA1;
        const int32_t GAMMA2;
        const uint32_t OMEGA;
        const uint32_t CTILDEBYTES;
        const uint32_t POLYZ_PACKEDBYTES;
        const uint32_t POLYW1_PACKEDBYTES;
        const uint32_t POLYETA_PACKEDBYTES;
};

#endif

#ifndef INDCPA_H
#define INDCPA_H
#include "params.h"
#include "poly_def.h"
#include <stdint.h>

void indcpa_keypair_derand(uint8_t pk[],
        uint8_t sk[],
        const uint8_t coins[]);

void indcpa_enc(uint8_t c[],
                                       const uint8_t m[],
                                       const uint8_t pk[],
                                       const uint8_t coins[]);

void indcpa_dec(uint8_t m[KYBER_INDCPA_MSGBYTES],
                                       const uint8_t c[],
                                       const uint8_t sk[]);

#endif

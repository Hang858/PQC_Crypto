#ifndef PARAMS_H
#define PARAMS_H

#include "mlkem.h"
#include "params_def.h"

extern mlkem_level_t g_curr_level;

/* Don't change parameters below this line */

extern struct Params const* params_list[];
#define KYBER_K                         (params_list[g_curr_level]->KYBER_K)
#define KYBER_ETA1                      (params_list[g_curr_level]->KYBER_ETA1)
#define KYBER_POLYCOMPRESSEDBYTES       (params_list[g_curr_level]->KYBER_POLYCOMPRESSEDBYTES)
#define KYBER_POLYVECCOMPRESSEDBYTES    (params_list[g_curr_level]->KYBER_POLYVECCOMPRESSEDBYTES)

#define KYBER_NTT_K     	1
#define KYBER_N             256
#define KYBER_COEFF_SIZE    (KYBER_N * 2)  /* sizeof(int16_t) */
#define KYBER_Q             3329

#if ENABLE_MLKEM_1024
#define KYBER_K_MAX                 4
#define KYBER_CIPHERTEXTBYTES_MAX   1568
#elif ENABLE_MLKEM_768
#define KYBER_K_MAX                 3
#define KYBER_CIPHERTEXTBYTES_MAX   1088
#else
#define KYBER_K_MAX                 2
#define KYBER_CIPHERTEXTBYTES_MAX   768
#endif

#define KYBER_MONT (-1044) // 2^16 mod q
#define KYBER_QINV (-3327) // q^-1 mod 2^16
  
#define KYBER_SYMBYTES 32   /* size in bytes of hashes, and seeds */
#define KYBER_SSBYTES  32   /* size in bytes of shared key */

#define KYBER_POLYBYTES     384
#define KYBER_POLYVECBYTES  (KYBER_K * KYBER_POLYBYTES)

#define KYBER_ETA2 2

#define KYBER_INDCPA_MSGBYTES       (KYBER_SYMBYTES)
#define KYBER_INDCPA_PUBLICKEYBYTES (KYBER_POLYVECBYTES + KYBER_SYMBYTES)
#define KYBER_INDCPA_SECRETKEYBYTES (KYBER_POLYVECBYTES)
#define KYBER_INDCPA_BYTES          (KYBER_POLYVECCOMPRESSEDBYTES + KYBER_POLYCOMPRESSEDBYTES)

#define KYBER_PUBLICKEYBYTES  (KYBER_INDCPA_PUBLICKEYBYTES)
/* 32 bytes of additional space to save H(pk) */
#define KYBER_SECRETKEYBYTES  (KYBER_INDCPA_SECRETKEYBYTES + KYBER_INDCPA_PUBLICKEYBYTES + 2*KYBER_SYMBYTES)
#define KYBER_CIPHERTEXTBYTES (KYBER_INDCPA_BYTES)

#endif

#ifndef PARAMS_H
#define PARAMS_H

#include "mldsa.h"
#include "params_def.h"
#include "mldsa44_params.h"
#include "mldsa65_params.h"
#include "mldsa87_params.h"

extern mldsa_level_t g_curr_level;

#define MLDSA_LEVEL_COUNT ((unsigned int)((ENABLE_MLDSA_44) + (ENABLE_MLDSA_65) + (ENABLE_MLDSA_87)))

static inline int mldsa_level_valid(mldsa_level_t level) {
    return (unsigned int)level < MLDSA_LEVEL_COUNT;
}

// Undefine potentially conflicting macros from Windows headers
#ifdef N
#undef N
#endif
#ifdef L
#undef L
#endif

extern struct Params const* params_list[];

#define K                               params_list[g_curr_level]->K
#define L                               params_list[g_curr_level]->L
#define ETA                             params_list[g_curr_level]->ETA
#define TAU                             params_list[g_curr_level]->TAU
#define BETA                            params_list[g_curr_level]->BETA
#define GAMMA1                          params_list[g_curr_level]->GAMMA1
#define GAMMA2                          params_list[g_curr_level]->GAMMA2
#define OMEGA                           params_list[g_curr_level]->OMEGA
#define CTILDEBYTES                     params_list[g_curr_level]->CTILDEBYTES
#define POLYZ_PACKEDBYTES               params_list[g_curr_level]->POLYZ_PACKEDBYTES
#define POLYW1_PACKEDBYTES              params_list[g_curr_level]->POLYW1_PACKEDBYTES
#define POLYETA_PACKEDBYTES             params_list[g_curr_level]->POLYETA_PACKEDBYTES

#define MLDSA_COEFF_SIZE		(N * 4)		// (N * sizeof(int32_t))
#define SEEDBYTES 32
#define CRHBYTES 64
#define TRBYTES 64
#define RNDBYTES 32
#define N 256
#define Q 8380417
#define D 13
#define ROOT_OF_UNITY 1753

#define POLYT1_PACKEDBYTES  320
#define POLYT0_PACKEDBYTES  416
#define POLYVECH_PACKEDBYTES (OMEGA + K)

#define CRYPTO_PUBLICKEYBYTES (SEEDBYTES + K*POLYT1_PACKEDBYTES)
#define CRYPTO_SECRETKEYBYTES (2*SEEDBYTES \
        + TRBYTES \
        + L*POLYETA_PACKEDBYTES \
        + K*POLYETA_PACKEDBYTES \
        + K*POLYT0_PACKEDBYTES)
#define CRYPTO_BYTES (CTILDEBYTES + L*POLYZ_PACKEDBYTES + POLYVECH_PACKEDBYTES)

#endif

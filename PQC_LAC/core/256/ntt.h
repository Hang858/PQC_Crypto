/*
Copyright (c) 2026 Yu Zhang.
Organization: State Key Laboratory of Cyberspace Security Defense,Institute of Information Engineering, CAS
              School of Cyber Security, University of Chinese Academy of Sciences
File Description: Declares NTT arithmetic routines and constants for the reference POLARLAC-256 instance.
*/

#ifndef NTT_H
#define NTT_H

#include <stdint.h>
#include "params.h"
#include "ntt_storage.h"

/// @brief Montgomery reduction modulo RL_KEM_Q using R = 2^16.
/// @details Since 2^16 = 1 (mod 257), this reduction can be used directly as
///          a standard modular reduction without any extra domain conversion.
/// @param[in] a Integer to be reduced.
/// @return A signed representative congruent to a modulo RL_KEM_Q.
static inline int16_t rl_kem_montgomery_reduce(int32_t a)
{
    int32_t t;
    int16_t u;

    u = (int16_t)((uint32_t)a * (uint32_t)QINV);
    t = a - (int32_t)u * RL_KEM_Q;
    return (int16_t)(t >> 16);
}

/// @brief Map an integer to the canonical interval [0, RL_KEM_Q).
/// @param[in] a Integer to be reduced modulo RL_KEM_Q.
/// @return Canonical representative of a modulo RL_KEM_Q.
static inline int16_t rl_kem_mod_q(int32_t a)
{
    int16_t t = rl_kem_montgomery_reduce(a);

    t += (int16_t)((t >> 15) & RL_KEM_Q);
    return t;
}

/* All operations return 0 on success, -1 on backend failure. Initialization
 * is automatic for standalone use. Serialize access to the shared OP driver
 * and reload these parameters after switching from another algorithm. */
int polarlac_ntt_init(void);

/// @brief Transform coefficients in place to NGCC F order.
int mq_poly_ntt(int16_t *a);

/// @brief Invert NGCC F order with the reference R16 factor (1 mod 257).
int mq_poly_intt(int16_t *a);

/// @brief Multiply pairs of coefficients in the NTT domain (F, F -> F).
int mq_poly_pointwise_mul(int16_t *r, const int16_t *a, const int16_t *b);

#endif

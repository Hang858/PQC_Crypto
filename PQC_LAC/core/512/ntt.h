/*
Copyright (c) 2026 Yu Zhang.
Organization: State Key Laboratory of Cyberspace Security Defense,Institute of Information Engineering, CAS
              School of Cyber Security, University of Chinese Academy of Sciences
File Description: Declares NTT arithmetic routines and constants for the reference POLARLAC-512 instance.
*/

#ifndef NTT_H
#define NTT_H

#include <stdint.h>
#include "params.h"
#include "ntt_storage.h"

/// @brief Montgomery reduction modulo RL_KEM_Q using R = 2^16.
/// @details For q = 769, R = 2^16 = 171 (mod q), so this returns
///          `a * R^{-1} mod q`. Use `rl_kem_mod_q` for canonical reduction.
/// @param[in] a Integer to be reduced.
/// @return A signed Montgomery-reduced representative modulo RL_KEM_Q.
static inline int16_t rl_kem_montgomery_reduce(int32_t a)
{
    int32_t t;
    int16_t u;

    u = (int16_t)((uint32_t)a * (uint32_t)QINV);
    t = a - (int32_t)u * RL_KEM_Q;
    return (int16_t)(t >> 16);
}

/// @brief Map an integer to the canonical interval [0, RL_KEM_Q).
/// @details Montgomery-reduced after multiplying by R = 171, cancelling the
///          R^{-1} factor introduced by Montgomery reduction.
/// @param[in] a Integer to be reduced modulo RL_KEM_Q.
/// @return Canonical representative of a modulo RL_KEM_Q in [0, RL_KEM_Q).
static inline int16_t rl_kem_mod_q(int32_t a)
{
    int16_t t;

    t = rl_kem_montgomery_reduce(a * 171);
    t += (t >> 15) & RL_KEM_Q;

    return t;
}

/* All operations return 0 on success, -1 on backend failure. Initialization
 * is automatic for standalone use. Serialize access to the shared OP driver
 * and reload these parameters after switching from another algorithm. */
int polarlac_ntt_init(void);

/// @brief Transform coefficients in place to NGCC F order.
int mq_poly_ntt(int16_t *a);

/// @brief Invert NGCC F order with the reference R16 factor (171 mod 769).
int mq_poly_intt(int16_t *a);

/// @brief Multiply pairs of coefficients in the NTT domain (F, F -> F).
int mq_poly_pointwise_mul(int16_t *r, const int16_t *a, const int16_t *b);

#endif

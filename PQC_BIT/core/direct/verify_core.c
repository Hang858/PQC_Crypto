/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Stateless verification protocol (bit_verify_internal & bit_sig_verify).
 * Kept in its own compilation unit so verify-only callers incur zero link
 * dependency on bit_randombytes, paraboloid mask sampling, or spectral checks.
 * Allocates its working buffers in a single heap block to stay within a 2 KB stack.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "bit_core_api.h"
#include "bounds.h"
#include "packing.h"
#include "w1.h"
#include "poly.h"
#include "symmetric.h"
#ifdef BIT_DIRECT_HW_NTT
#include "bit_hw_ntt.h"
#endif

typedef struct {
    unsigned char seed_A[BIT_SEEDBYTES];
    unsigned char challenge[BIT_CHALLENGEBYTES];
    unsigned char c_prime[BIT_CHALLENGEBYTES];
    unsigned char tr[BIT_TRBYTES];
#if BIT_MODE == 512
    unsigned char packed_w1[BIT_POLYVECK_W1_BYTES];
    bit_challenge_ctx challenge_ctx;
#else
    unsigned char message_hash[BIT_MESSAGEBYTES];
    unsigned char hash_input[BIT_MESSAGEBYTES + BIT_POLYVECK_W1_BYTES];
#endif
#if BIT_BACKEND_AVX2
    poly_matrix_ntt A_0_ntt;
#endif
#if !(defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128)
    polyveck_ntt public_ntt;
#endif
    polyvecm1 z1;
    polyveck h;
    union {
        polyveck public_vector;
        struct {
#if !(defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128)
            polyvecl_ntt z1_tail_ntt;
            poly_ntt z0_ntt;
#endif
            poly c_poly;
            polyveck w_hat_prime;
        } eval;
    } work;
} bit_verify_ws;

int bit_verify_internal(const uint8_t *sig, size_t siglen, const uint8_t *m, size_t mlen,
                        const uint8_t pk[BIT_PUBLICKEYBYTES])
{
    bit_verify_ws *ws;
    int status = -1;

    if (sig == NULL || (m == NULL && mlen != 0) || pk == NULL || mlen > SIZE_MAX - BIT_TRBYTES ||
        siglen != BIT_SIGNBYTES)
        return -1;
    if (m == NULL)
        m = (const uint8_t *)"";

    ws = (bit_verify_ws *)malloc(sizeof(*ws));
    if (ws == NULL)
        return -1;

    if (unpack_pk(ws->seed_A, &ws->work.public_vector, pk) != 0)
        goto cleanup;
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    polyveck_public_to_ntt(NULL, &ws->work.public_vector);
#else
    polyveck_public_to_ntt(&ws->public_ntt, &ws->work.public_vector);
#endif

    if (unpack_sig_verify(&ws->z1, &ws->h, ws->challenge, sig) != 0)
        goto cleanup;

#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    bit_hw_ntt_load_z1((int16_t (*)[BIT_N])ws->z1.vec);
#else
    for (int i = 0; i < BIT_L; i++)
        poly_to_ntt_centered(&ws->work.eval.z1_tail_ntt.vec[i], &ws->z1.vec[i + 1]);
    poly_to_ntt_centered(&ws->work.eval.z0_ntt, &ws->z1.vec[0]);
#endif

    if (bit_hash(ws->tr, pk, BIT_PUBLICKEYBYTES) != 0)
        goto cleanup;
#if BIT_MODE != 512
    if (bit_hash_message(ws->message_hash, ws->tr, BIT_TRBYTES, m, mlen) != 0)
        goto cleanup;
#endif
    if (poly_challenge(&ws->work.eval.c_poly, ws->challenge) != 0)
        goto cleanup;

#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    if (polyveck_compute_w_hat_prime_ntt_stream(
            &ws->work.eval.w_hat_prime, ws->seed_A, NULL, NULL, NULL, &ws->z1.vec[0],
            &ws->work.eval.c_poly) != 0)
        goto cleanup;
#elif BIT_BACKEND_REF
    /* Matrix A is consumed only once in Verify: stream row-by-row on ref. */
    if (polyveck_compute_w_hat_prime_ntt_stream(
            &ws->work.eval.w_hat_prime, ws->seed_A, &ws->public_ntt, &ws->work.eval.z1_tail_ntt,
            &ws->work.eval.z0_ntt, &ws->z1.vec[0], &ws->work.eval.c_poly) != 0)
        goto cleanup;
#else
    if (poly_matrix_expand_ntt(&ws->A_0_ntt, ws->seed_A) != 0)
        goto cleanup;
    polyveck_compute_w_hat_prime_ntt(&ws->work.eval.w_hat_prime, &ws->A_0_ntt, &ws->public_ntt,
                                     &ws->work.eval.z1_tail_ntt, &ws->work.eval.z0_ntt,
                                     &ws->z1.vec[0], &ws->work.eval.c_poly);
#endif



#if BIT_MODE == 512
    memset(&ws->challenge_ctx, 0, sizeof(ws->challenge_ctx));
    polyveck_pack_w1(ws->packed_w1, &ws->work.eval.w_hat_prime);
    if (bit_challenge_init(&ws->challenge_ctx, ws->tr, m, mlen) != 0)
        goto cleanup;
    int hash_status = bit_challenge_hash(ws->c_prime, &ws->challenge_ctx, ws->packed_w1);
    bit_challenge_release(&ws->challenge_ctx);
    if (hash_status != 0)
        goto cleanup;
#else
    memcpy(ws->hash_input, ws->message_hash, BIT_MESSAGEBYTES);
    recover_w1(ws->hash_input + BIT_MESSAGEBYTES, &ws->work.eval.w_hat_prime, &ws->h);
    if (bit_hash_challenge(ws->c_prime, ws->hash_input, sizeof(ws->hash_input)) != 0)
        goto cleanup;
#endif

    status = memcmp(ws->challenge, ws->c_prime, BIT_CHALLENGEBYTES) == 0 ? 0 : -1;
cleanup:
    free(ws);
    return status;
}

int bit_sig_verify(const unsigned char *sig, unsigned long long siglen, const unsigned char *m,
                   unsigned long long mlen, const unsigned char *pk,
                   unsigned long long pk_len_bytes)
{
    if (siglen != BIT_SIGNBYTES || pk_len_bytes != BIT_PUBLICKEYBYTES ||
        mlen > SIZE_MAX - BIT_TRBYTES)
        return -1;
    return bit_verify_internal(sig, (size_t)siglen, m, (size_t)mlen, pk);
}

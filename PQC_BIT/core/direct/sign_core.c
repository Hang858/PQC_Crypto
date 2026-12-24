/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Stateless core KeyGen and Sign protocol (bit_keygen_internal, bit_sign_internal).
 * Allocates disjoint-phase workspace unions in a single heap block per call so
 * execution fits within a 2 KB stack, with zero link dependency on bit_randombytes.
 */
#ifdef BIT_BENCH_TRACE
#include "bit_bench_trace.h"
#else
#define BIT_BENCH_COUNT(counter) ((void)0)
#endif

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "bit_core_api.h"
#include "bounds.h"
#include "ct.h"
#include "packing.h"
#include "w1.h"
#include "parabola.h"
#include "poly.h"
#include "spectral.h"
#include "symmetric.h"
#ifdef BIT_DIRECT_HW_NTT
#include "bit_hw_ntt.h"
#endif
#if BIT_BACKEND_REF
#include "parabola_ref_ws.h"
#endif

BIT_STATIC_ASSERT(sizeof(polyvecy) == sizeof(polyvecm1) + sizeof(polyveck), y_split_exact);

typedef struct {
    unsigned char seed_A[BIT_SEEDBYTES];
    unsigned char prf_key[BIT_SEEDBYTES];
    unsigned char rho_key[BIT_KEYGEN_RHO_BYTES];
    unsigned char tr[BIT_TRBYTES];
#if BIT_BACKEND_AVX2
    poly_matrix_ntt A_0_ntt;
#endif
    polyvecl s_0;
    polyveck e;
#if !(defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128)
    union {
        polyvecl_ntt s_0_ntt;
    } work;
#endif
    polyveck public_vector;
} bit_keygen_ws;

int bit_keygen_internal(uint8_t pk[BIT_PUBLICKEYBYTES], uint8_t sk[BIT_SECRETKEYBYTES],
                        const uint8_t xi[BIT_SEEDBYTES])
{
    bit_keygen_ws *ws;
    int status = -1;
    uint16_t nonce = 0;
    unsigned attempt;

    if (pk == NULL || sk == NULL || xi == NULL)
        return -1;

    ws = (bit_keygen_ws *)malloc(sizeof(*ws));
    if (ws == NULL)
        return -1;

    if (bit_keygen_expand(ws->seed_A, ws->prf_key, ws->rho_key, xi) != 0)
        goto cleanup;
    BIT_CT_DECLASSIFY(ws->seed_A, sizeof(ws->seed_A));

    for (attempt = 0; attempt < BIT_KEYGEN_MAX_ITERS; attempt++) {
        BIT_BENCH_COUNT(bit_bench_keygen_attempts);
#if BIT_BACKEND_AVX2 && BIT_MODE != 512
        if (polyvec_sample_S1_keypair(&ws->s_0, &ws->e, ws->rho_key, &nonce) != 0)
            goto cleanup;
#else
        if (polyvecl_sample_S1(&ws->s_0, ws->rho_key, &nonce) != 0 ||
            polyveck_sample_S1(&ws->e, ws->rho_key, &nonce) != 0)
            goto cleanup;
#endif
        uint64_t bound = bit_keygen_spectral_bound_sq(&ws->s_0, &ws->e);
        if (bound == UINT64_MAX)
            goto cleanup;
        int reject = bound > BIT_PARABOLA_BETA2;
        BIT_CT_DECLASSIFY(&reject, sizeof(reject));
        if (!reject)
            break;
    }
    if (attempt == BIT_KEYGEN_MAX_ITERS)
        goto cleanup;

#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    bit_hw_ntt_load_s0((const int16_t (*)[BIT_N])ws->s_0.vec);
    if (poly_matrix_mul_vector_ntt_stream(&ws->public_vector, ws->seed_A, NULL) != 0)
        goto cleanup;
#else
    polyvecl_to_ntt(&ws->work.s_0_ntt, &ws->s_0);
#if BIT_BACKEND_REF
    /* Matrix A is consumed only once in KeyGen: stream row-by-row on ref (same XOF
     * work, zero K*L matrix stack/cache traffic under both LOW_STACK=0 and 1). */
    if (poly_matrix_mul_vector_ntt_stream(&ws->public_vector, ws->seed_A, &ws->work.s_0_ntt) != 0)
        goto cleanup;
#else
    if (poly_matrix_expand_ntt(&ws->A_0_ntt, ws->seed_A) != 0)
        goto cleanup;
    poly_matrix_mul_vector_ntt(&ws->public_vector, &ws->A_0_ntt, &ws->work.s_0_ntt);
#endif
#endif
    polyveck_add_small(&ws->public_vector, &ws->public_vector, &ws->e);
    polyveck_canonicalize(&ws->public_vector);

    pack_pk(pk, ws->seed_A, &ws->public_vector);
    if (bit_hash(ws->tr, pk, BIT_PUBLICKEYBYTES) != 0)
        goto cleanup;
    pack_sk(sk, ws->seed_A, &ws->public_vector, ws->prf_key, ws->tr, &ws->s_0, &ws->e);

    status = 0;
cleanup:
    bit_zeroize(ws->seed_A, sizeof(ws->seed_A));
    bit_zeroize(ws->prf_key, sizeof(ws->prf_key));
    bit_zeroize(ws->rho_key, sizeof(ws->rho_key));
#if !(defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128)
    bit_zeroize(&ws->work, sizeof(ws->work));
#endif
    bit_zeroize(&ws->s_0, sizeof(ws->s_0));
    bit_zeroize(&ws->e, sizeof(ws->e));
    free(ws);
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    bit_hw_ntt_clear_se();
#endif
    return status;
}

typedef struct {
    unsigned char seed_A[BIT_SEEDBYTES];
    unsigned char challenge[BIT_CHALLENGEBYTES];
    unsigned char message_hash[BIT_MESSAGEBYTES];
    unsigned char prf_key[BIT_SEEDBYTES];
    unsigned char tr[BIT_TRBYTES];
    unsigned char temp_seed_y[BIT_MASK_SEEDBYTES];
#if BIT_USE_SHAKE
    uint8_t candidate_coins[1 + BIT_RESPONSE_COIN_BYTES];
#else
    uint8_t candidate_coins[BIT_RESPONSE_COIN_BYTES];
    unsigned char b_batch[32];
#endif
#if BIT_MODE == 512
    bit_challenge_ctx challenge_ctx;
    unsigned char packed_w1[BIT_POLYVECK_W1_BYTES];
#else
    unsigned char hash_input[BIT_MESSAGEBYTES + BIT_POLYVECK_W1_BYTES];
#endif
#if !BIT_LOW_STACK
    poly_matrix_ntt A_0_ntt;
#endif
#if !(defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128)
    polyveck_ntt public_ntt;
    polyvecl s_0;
    polyveck e;
#endif
    union {
        polyvecy full;
        struct {
            polyvecm1 response;
            polyveck tail;
        } split;
    } y;
#if BIT_BACKEND_AVX2
    bit_pspm_se_precomp se_pspm;
#endif
    /* Disjoint-lifetime workspace union: init || mask_ws || attempt. */
    union {
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
        /* Resident NTT slots hold b_ntt, s0_ntt, e_ntt after init, so s0/e
         * never outlive unpack_sk + prepare_se and overlap with mask_ws (-4.6 KB). */
        struct {
            polyveck public_vec;
            polyvecl s_0;
            polyveck e;
        } init;
#else
        polyveck init_public;
#endif
#if BIT_BACKEND_REF
        bit_direct_ref_workspace mask_ws;
#endif
        struct {
            polyveck w;
            polyveck w1;
            poly c_poly;
            sparse_challenge c_sparse;
            union {
#if !(defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128)
                struct {
                    polyvecl_ntt y1_ntt;
                    poly_ntt y0_ntt;
                } commit;
#endif
                struct {
                    polyvecl c_s;
                    polyveck shift;
                } resp;
                polyveck hint;
            } stage;
        } attempt;
    } work;
} bit_sign_ws;

int bit_sign_internal(uint8_t sig[BIT_SIGNBYTES], size_t *siglen, const uint8_t *m, size_t mlen,
                      const uint8_t sk[BIT_SECRETKEYBYTES], const uint8_t rnd[BIT_RND_BYTES])
{
    bit_sign_ws *ws;
    uint64_t y_norm = 0;
#if !BIT_USE_SHAKE
    size_t b_bit_pos = 0;
    uint16_t b_block = 0;
    uint16_t resp_nonce = 0;
#endif
    int status = -1;

    if (sk == NULL || (m == NULL && mlen != 0) || sig == NULL || siglen == NULL || rnd == NULL ||
        mlen > SIZE_MAX - BIT_TRBYTES)
        return -1;

    *siglen = 0;
    if (m == NULL)
        m = (const uint8_t *)"";

    ws = (bit_sign_ws *)malloc(sizeof(*ws));
    if (ws == NULL) {
        bit_zeroize(sig, BIT_SIGNBYTES);
        return -1;
    }
#if BIT_MODE == 512
    memset(&ws->challenge_ctx, 0, sizeof(ws->challenge_ctx));
#endif
#if BIT_USE_SHAKE
    const uint8_t *response_coin = ws->candidate_coins + 1;
#else
    const uint8_t *response_coin = ws->candidate_coins;
#endif

#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    if (unpack_sk(ws->seed_A, &ws->work.init.public_vec, ws->prf_key, ws->tr, &ws->work.init.s_0,
                  &ws->work.init.e, sk) != 0)
        goto cleanup;

    BIT_CT_DECLASSIFY(ws->seed_A, sizeof(ws->seed_A));
    BIT_CT_DECLASSIFY(&ws->work.init.public_vec, sizeof(ws->work.init.public_vec));
    BIT_CT_DECLASSIFY(ws->tr, sizeof(ws->tr));

    polyveck_public_to_ntt(NULL, &ws->work.init.public_vec);
    bit_hw_ntt_prepare_se((const int16_t (*)[BIT_N])ws->work.init.s_0.vec,
                             (const int16_t (*)[BIT_N])ws->work.init.e.vec);
    bit_zeroize(&ws->work.init, sizeof(ws->work.init));
#else
    if (unpack_sk(ws->seed_A, &ws->work.init_public, ws->prf_key, ws->tr, &ws->s_0, &ws->e, sk) !=
        0)
        goto cleanup;

    BIT_CT_DECLASSIFY(ws->seed_A, sizeof(ws->seed_A));
    BIT_CT_DECLASSIFY(&ws->work.init_public, sizeof(ws->work.init_public));
    BIT_CT_DECLASSIFY(ws->tr, sizeof(ws->tr));

    polyveck_public_to_ntt(&ws->public_ntt, &ws->work.init_public);
#endif

    if (bit_hash_message(ws->message_hash, ws->tr, BIT_TRBYTES, m, mlen) != 0)
        goto cleanup;
#if BIT_MODE == 512
    if (bit_challenge_init(&ws->challenge_ctx, ws->tr, m, mlen) != 0)
        goto cleanup;
#else
    memcpy(ws->hash_input, ws->message_hash, BIT_MESSAGEBYTES);
#endif

#if BIT_USE_SHAKE
    if (bit_sign_prf(ws->temp_seed_y, NULL, 0, BIT_DOM_SIGN_PRF, ws->prf_key, rnd, BIT_RND_BYTES,
                     ws->message_hash, BIT_MESSAGEBYTES) != 0)
#else
    if (bit_sign_prf(ws->temp_seed_y, ws->b_batch, sizeof(ws->b_batch), BIT_DOM_SIGN_PRF,
                     ws->prf_key, rnd, BIT_RND_BYTES, ws->message_hash, BIT_MESSAGEBYTES) != 0)
#endif
        goto cleanup;

#if BIT_BACKEND_AVX2
    polyvec_prepare_challenge_mul_se(&ws->se_pspm, &ws->s_0, &ws->e);
#endif

    uint16_t mask_nonce = 0;
#if BIT_BACKEND_REF
    if (bit_parabola_sample_mask_ws(&ws->y.full, &y_norm, ws->temp_seed_y, &mask_nonce,
                                    &ws->work.mask_ws) != 0)
        goto cleanup;
#else
    if (bit_parabola_sample_mask(&ws->y.full, &y_norm, ws->temp_seed_y, &mask_nonce) != 0)
        goto cleanup;
    /* Expand A after initial mask sampling so A_0_ntt stays hot in L1/L2 for iteration 1. */
    if (poly_matrix_expand_ntt(&ws->A_0_ntt, ws->seed_A) != 0)
        goto cleanup;
#endif

#if BIT_BACKEND_REF && !BIT_LOW_STACK
    unsigned matrix_cached = 0;
#endif
    while (1) {
        BIT_BENCH_COUNT(bit_bench_sign_attempts);
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
        bit_hw_ntt_load_y((const int16_t (*)[BIT_N])ws->y.full.vec);
#if BIT_LOW_STACK
        if (polyveck_compute_w_ntt_stream(&ws->work.attempt.w, ws->seed_A, NULL, NULL, NULL,
                                          &ws->y.full) != 0)
            goto cleanup;
#else
        if (!matrix_cached) {
            if (polyveck_compute_w_ntt_cache(&ws->work.attempt.w, &ws->A_0_ntt, ws->seed_A, NULL,
                                             NULL, NULL, &ws->y.full) != 0)
                goto cleanup;
            matrix_cached = 1;
        } else {
            polyveck_compute_w_ntt(&ws->work.attempt.w, &ws->A_0_ntt, NULL, NULL, NULL,
                                   &ws->y.full);
        }
#endif
#else
        polyvecy_y1_to_ntt(&ws->work.attempt.stage.commit.y1_ntt, &ws->y.full);
        poly_to_ntt(&ws->work.attempt.stage.commit.y0_ntt, &ws->y.full.vec[0]);
#if BIT_LOW_STACK
        if (polyveck_compute_w_ntt_stream(&ws->work.attempt.w, ws->seed_A, &ws->public_ntt,
                                          &ws->work.attempt.stage.commit.y1_ntt,
                                          &ws->work.attempt.stage.commit.y0_ntt, &ws->y.full) != 0)
            goto cleanup;
#elif BIT_BACKEND_REF
        if (!matrix_cached) {
            if (polyveck_compute_w_ntt_cache(&ws->work.attempt.w, &ws->A_0_ntt, ws->seed_A,
                                             &ws->public_ntt,
                                             &ws->work.attempt.stage.commit.y1_ntt,
                                             &ws->work.attempt.stage.commit.y0_ntt,
                                             &ws->y.full) != 0)
                goto cleanup;
            matrix_cached = 1;
        } else {
            polyveck_compute_w_ntt(&ws->work.attempt.w, &ws->A_0_ntt, &ws->public_ntt,
                                   &ws->work.attempt.stage.commit.y1_ntt,
                                   &ws->work.attempt.stage.commit.y0_ntt, &ws->y.full);
        }
#else
        polyveck_compute_w_ntt(&ws->work.attempt.w, &ws->A_0_ntt, &ws->public_ntt,
                               &ws->work.attempt.stage.commit.y1_ntt,
                               &ws->work.attempt.stage.commit.y0_ntt, &ws->y.full);
#endif
#endif

#ifdef BIT_DIRECT_HW_NTT
        if (bit_hw_ntt_failed())
            goto cleanup;
#endif
#if BIT_MODE == 512
        polyveck_highbits(&ws->work.attempt.w1, &ws->work.attempt.w);
        polyveck_pack_w1(ws->packed_w1, &ws->work.attempt.w1);
        if (bit_challenge_hash(ws->challenge, &ws->challenge_ctx, ws->packed_w1) != 0)
            goto cleanup;
#else
        highbits_and_pack_w1(ws->hash_input + BIT_MESSAGEBYTES, &ws->work.attempt.w1,
                             &ws->work.attempt.w);
        if (bit_hash_challenge(ws->challenge, ws->hash_input, sizeof(ws->hash_input)) != 0)
            goto cleanup;
#endif

#if BIT_USE_SHAKE
        /* The group's final stream gives the sign bit followed by the Bernoulli coin. */
        uint16_t controls_nonce = (uint16_t)(mask_nonce - 1U);
        if (bit_xof256_dom_nonce(BIT_DOM_SIGN_STREAM, ws->candidate_coins,
                                 sizeof(ws->candidate_coins), ws->temp_seed_y, BIT_MASK_SEEDBYTES,
                                 controls_nonce) != 0)
            goto cleanup;
        uint8_t b_val = ws->candidate_coins[0] & 1U;
#else
        if (b_bit_pos == sizeof(ws->b_batch) * 8U) {
            if (b_block == UINT16_MAX)
                goto cleanup;
            if (bit_xof256_dom_nonce(BIT_DOM_SIGN_B, ws->b_batch, sizeof(ws->b_batch),
                                     ws->temp_seed_y, BIT_MASK_SEEDBYTES, b_block++) != 0)
                goto cleanup;
            b_bit_pos = 0;
        }
        uint8_t b_val = (uint8_t)((ws->b_batch[b_bit_pos >> 3] >> (b_bit_pos & 7U)) & 1U);
        b_bit_pos++;
#endif

        if (poly_challenge(&ws->work.attempt.c_poly, ws->challenge) != 0)
            goto cleanup;
        {
            /* Fused sparse extraction + conditional negation in a single 256-coeff pass. */
            const int32_t cneg_mask = -(int32_t)b_val;
            poly_coeff_t *cc = ws->work.attempt.c_poly.coeffs;
            sparse_challenge *sp = &ws->work.attempt.c_sparse;
            int ctr = 0;
            sp->bflip = b_val;
            for (int i = 0; i < BIT_N; i++) {
                int32_t v = cc[i];
                if (v != 0) {
                    sp->pos[ctr] = (sparse_pos_t)i;
                    sp->sign[ctr] = (int8_t)v;
                    ctr++;
                    cc[i] = (poly_coeff_t)((v ^ cneg_mask) - cneg_mask);
                }
            }
        }

#if BIT_BACKEND_AVX2
        polyvec_mul_challenge_no_reduce_se_pspm(&ws->work.attempt.stage.resp.c_s,
                                                &ws->work.attempt.stage.resp.shift, &ws->se_pspm,
                                                &ws->work.attempt.c_sparse);
#elif defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
        bit_hw_ntt_mul_se((int16_t (*)[BIT_N])ws->work.attempt.stage.resp.c_s.vec,
                             (int16_t (*)[BIT_N])ws->work.attempt.stage.resp.shift.vec,
                             ws->work.attempt.c_poly.coeffs);
        if (bit_hw_ntt_failed())
            goto cleanup;
#else
        polyvecl_mul_challenge_no_reduce(&ws->work.attempt.stage.resp.c_s, &ws->s_0,
                                         &ws->work.attempt.c_sparse);
        polyveck_mul_challenge_no_reduce(&ws->work.attempt.stage.resp.shift, &ws->e,
                                         &ws->work.attempt.c_sparse);
#endif

#if !BIT_USE_SHAKE
        if (resp_nonce == UINT16_MAX ||
            bit_xof256_dom_nonce(BIT_DOM_RESP_COIN, ws->candidate_coins,
                                 sizeof(ws->candidate_coins), ws->temp_seed_y, BIT_MASK_SEEDBYTES,
                                 resp_nonce++) != 0)
            goto cleanup;
#endif
        if (bit_parabola_reject_response(&ws->y.full, y_norm, &ws->work.attempt.c_poly,
                                         &ws->work.attempt.stage.resp.c_s,
                                         &ws->work.attempt.stage.resp.shift, response_coin))
            goto retry;

        int hb_reject = poly_reject_highbits_bimodal(&ws->work.attempt.w1.vec[0],
                                                     &ws->work.attempt.w.vec[0],
                                                     &ws->work.attempt.c_sparse);
        BIT_CT_HAETAE_PUBLIC(&hb_reject, sizeof(hb_reject));
        if (hb_reject)
            goto retry;

        polyveck_make_hint(&ws->work.attempt.stage.hint, &ws->work.attempt.w1, &ws->work.attempt.w,
                           &ws->y.split.tail, &ws->work.attempt.c_poly, b_val);

        BIT_CT_HAETAE_PUBLIC(&ws->y.split.response, sizeof(ws->y.split.response));
        BIT_CT_HAETAE_PUBLIC(&ws->work.attempt.stage.hint, sizeof(ws->work.attempt.stage.hint));

        if (BIT_NAMESPACE(pack_sig_checked)(sig, &ws->y.split.response,
                                            &ws->work.attempt.stage.hint, ws->challenge) != 0)
            goto retry;

        break;
    retry:;
#if BIT_BACKEND_REF
        if (bit_parabola_sample_mask_ws(&ws->y.full, &y_norm, ws->temp_seed_y, &mask_nonce,
                                        &ws->work.mask_ws) != 0)
            goto cleanup;
#else
        if (bit_parabola_sample_mask(&ws->y.full, &y_norm, ws->temp_seed_y, &mask_nonce) != 0)
            goto cleanup;
#endif
    }

    status = 0;
    *siglen = BIT_SIGNBYTES;

cleanup:
    /* The output buffer contains a signature only on success. */
    if (status != 0)
        bit_zeroize(sig, BIT_SIGNBYTES);
#if BIT_MODE == 512
    bit_challenge_release(&ws->challenge_ctx);
#endif
    bit_zeroize(ws->temp_seed_y, sizeof(ws->temp_seed_y));
    bit_zeroize(ws->prf_key, sizeof(ws->prf_key));
    bit_zeroize(ws->candidate_coins, sizeof(ws->candidate_coins));
#if !BIT_USE_SHAKE
    bit_zeroize(ws->b_batch, sizeof(ws->b_batch));
#endif
#if !(defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128)
    bit_zeroize(&ws->s_0, sizeof(ws->s_0));
    bit_zeroize(&ws->e, sizeof(ws->e));
#endif
    bit_zeroize(&ws->y, sizeof(ws->y));
    bit_zeroize(&ws->work, sizeof(ws->work));
#if BIT_BACKEND_AVX2
    bit_zeroize(&ws->se_pspm, sizeof(ws->se_pspm));
#endif
    free(ws);
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    bit_hw_ntt_clear_se();
#endif
    return status;
}

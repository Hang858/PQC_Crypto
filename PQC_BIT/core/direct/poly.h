/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Unified polynomial, vector, matrix, and mod-q reduction types & contracts
 * across BiT-128, BiT-256, and BiT-512 (portable ref, low-stack ref, and AVX2).
 */
#ifndef BIT_INTERNAL_POLY_H
#define BIT_INTERNAL_POLY_H

#include <stddef.h>
#include <stdint.h>
#include "params.h"

#if BIT_MODE == 512
typedef int32_t poly_coeff_t;
typedef uint32_t poly_ucoeff_t;
typedef int64_t poly_wide_t;
#else
typedef int16_t poly_coeff_t;
typedef uint16_t poly_ucoeff_t;
typedef int32_t poly_wide_t;
#endif

#if BIT_MODE == 128
typedef uint8_t sparse_pos_t;
#else
typedef uint16_t sparse_pos_t;
#endif

static inline int32_t ct_abs(int32_t x)
{
    int32_t mask = x >> 31;
    return (x ^ mask) - mask;
}

typedef struct {
    poly_coeff_t coeffs[BIT_N];
} BIT_ALIGN poly;

typedef struct {
    poly_coeff_t coeffs[BIT_N];
} BIT_ALIGN poly_ntt;

typedef struct {
    sparse_pos_t pos[BIT_TAU];
    int8_t sign[BIT_TAU];
    uint8_t bflip;
} sparse_challenge;

typedef struct { poly vec[BIT_K]; } polyveck;
typedef struct { poly vec[BIT_L]; } polyvecl;
typedef struct { poly vec[BIT_L + 1]; } polyvecm1;
typedef struct { poly vec[BIT_L + BIT_K + 1]; } polyvecy;

typedef struct { poly_ntt vec[BIT_K]; } polyveck_ntt;
typedef struct { poly_ntt vec[BIT_L]; } polyvecl_ntt;
typedef struct { polyvecl_ntt vec[BIT_K]; } poly_matrix_ntt;

#if BIT_BACKEND_AVX2
typedef struct {
    uint64_t words[2 * BIT_N];
} BIT_ALIGN bit_pspm_se_precomp;
#endif

/* ==========================================================================
 * Modular Reduction Helpers
 * ========================================================================== */
#define reduce_barrett BIT_NAMESPACE(reduce_barrett)
static inline poly_ucoeff_t reduce_barrett(poly_wide_t a)
{
#if BIT_MODE == 512
    int64_t t = (a * BIT_BARRETT_MULT) >> BIT_BARRETT_SHIFT;
    a -= t * BIT_Q;
    a += (a >> 63) & BIT_Q;
    a -= BIT_Q;
    a += (a >> 63) & BIT_Q;
    return (uint32_t)a;
#else
    int32_t t = (int32_t)(((int64_t)a * BIT_BARRETT_MULT) >> BIT_BARRETT_SHIFT);
    a -= t * BIT_Q;
    a += (a >> 31) & BIT_Q;
    a -= BIT_Q;
    a += (a >> 31) & BIT_Q;
    return (uint16_t)a;
#endif
}

#if BIT_MODE == 128 && BIT_Q == 7681
static inline uint16_t reduce_hw_coeff_7681(int16_t value)
{
    /* 8192 = q + 511. Folding any int16_t gives [-2044, 9724],
     * so one conditional +q and one conditional -q reduce to [0, q-1]. */
    int32_t v = ((uint16_t)value & 8191U) + ((int32_t)value >> 13) * 511;
    v += (v >> 31) & BIT_Q;
    v -= BIT_Q;
    v += (v >> 31) & BIT_Q;
    return (uint16_t)v;
}
#endif

#if BIT_MODE == 512
static inline int32_t reduce_modq(int32_t a)
{
    a -= BIT_Q;
    a += (a >> 31) & BIT_Q;
    return a;
}

static inline int32_t reduce_signed_modq(int64_t a)
{
    a += BIT_Q & ((a + BIT_Q_HALF) >> 63);
    a -= BIT_Q & ((BIT_Q_HALF - a) >> 63);
    return (int32_t)a;
}

static inline uint32_t reduce_to_unsigned(int32_t c)
{
    return (uint32_t)(c + ((c >> 31) & BIT_Q));
}

static inline int32_t reduce_to_signed(uint32_t t)
{
    int64_t t64 = t;
    int64_t mask = ((BIT_Q / 2) - t64) >> 63;
    return (int32_t)(t64 - (BIT_Q & mask));
}

static inline int32_t reduce_signed_barrett(int64_t a)
{
    return reduce_to_signed(reduce_barrett(a));
}
#else /* BIT_MODE == 128 || BIT_MODE == 256 */
static inline int16_t reduce_modq(int32_t a)
{
    a -= BIT_Q;
    a += (a >> 31) & BIT_Q;
    return (int16_t)a;
}

static inline int16_t reduce_signed_modq(int32_t a)
{
    a += BIT_Q & ((a + BIT_Q_HALF) >> 31);
    a -= BIT_Q & ((BIT_Q_HALF - a) >> 31);
    return (int16_t)a;
}

static inline uint16_t reduce_to_unsigned(int16_t c)
{
#if BIT_GAMMA1 >= BIT_Q && BIT_MODE == 256
    /* BiT-256 / BiT-compact-256 mask gamma1 > q, so full Barrett reduction is required. */
    return reduce_barrett(c);
#else
    return (uint16_t)(c + ((c >> 15) & BIT_Q));
#endif
}

static inline int16_t reduce_to_signed(uint16_t t)
{
    int32_t t32 = t;
    int32_t mask = ((BIT_Q / 2) - t32) >> 31;
    return (int16_t)(t32 - (BIT_Q & mask));
}

static inline int16_t reduce_signed_barrett(int32_t a)
{
    return reduce_to_signed(reduce_barrett(a));
}
#endif

/* ==========================================================================
 * Polynomial & Module Ring Operations (Namespaced)
 * ========================================================================== */
#define poly_sample_S1                  BIT_NAMESPACE(poly_sample_S1)
#define poly_challenge                  BIT_NAMESPACE(poly_challenge)
#define poly_challenge_to_sparse        BIT_NAMESPACE(poly_challenge_to_sparse)
#define poly_cneg                       BIT_NAMESPACE(poly_cneg)
#define poly_add                        BIT_NAMESPACE(poly_add)
#define poly_add_no_reduce              BIT_NAMESPACE(poly_add_no_reduce)
#define poly_add_small                  BIT_NAMESPACE(poly_add_small)
#define poly_to_ntt                     BIT_NAMESPACE(poly_to_ntt)
#define poly_to_ntt_centered            BIT_NAMESPACE(poly_to_ntt_centered)
#define poly_from_ntt                   BIT_NAMESPACE(poly_from_ntt)
#define poly_from_ntt_inplace           BIT_NAMESPACE(poly_from_ntt_inplace)
#define poly_from_ntt_raw               BIT_NAMESPACE(poly_from_ntt_raw)
#define poly_ntt_basemul_raw            BIT_NAMESPACE(poly_ntt_basemul_raw)
#define poly_ntt_basemul_acc_raw        BIT_NAMESPACE(poly_ntt_basemul_acc_raw)
#define poly_ntt_dot3_raw               BIT_NAMESPACE(poly_ntt_dot3_raw)
#define poly_ntt_montgomery_lift        BIT_NAMESPACE(poly_ntt_montgomery_lift)
#define poly_ntt_zero                   BIT_NAMESPACE(poly_ntt_zero)
#define poly_mul_challenge_no_reduce    BIT_NAMESPACE(poly_mul_challenge_no_reduce)
#define poly_highbits                   BIT_NAMESPACE(poly_highbits)
#define poly_canonicalize               BIT_NAMESPACE(poly_canonicalize)
#define decompose_hint                  BIT_NAMESPACE(decompose_hint)
#define poly_pack_w1                    BIT_NAMESPACE(poly_pack_w1)
#define poly_reject_highbits_bimodal    BIT_NAMESPACE(poly_reject_highbits_bimodal)

#define poly_matrix_expand_ntt          BIT_NAMESPACE(poly_matrix_expand_ntt)
#define polyvecl_sample_S1              BIT_NAMESPACE(polyvecl_sample_S1)
#define polyveck_sample_S1              BIT_NAMESPACE(polyveck_sample_S1)
#define poly_matrix_mul_vector_ntt      BIT_NAMESPACE(poly_matrix_mul_vector_ntt)
#define polyvecl_to_ntt                 BIT_NAMESPACE(polyvecl_to_ntt)
#define polyvecy_y1_to_ntt              BIT_NAMESPACE(polyvecy_y1_to_ntt)
#define polyveck_from_ntt               BIT_NAMESPACE(polyveck_from_ntt)
#define polyveck_from_ntt_raw           BIT_NAMESPACE(polyveck_from_ntt_raw)
#define polyveck_add_small              BIT_NAMESPACE(polyveck_add_small)
#define polyveck_canonicalize           BIT_NAMESPACE(polyveck_canonicalize)
#define polyveck_public_to_ntt          BIT_NAMESPACE(polyveck_public_to_ntt)
#define polyvecl_mul_challenge_no_reduce BIT_NAMESPACE(polyvecl_mul_challenge_no_reduce)
#define polyveck_mul_challenge_no_reduce BIT_NAMESPACE(polyveck_mul_challenge_no_reduce)
#define polyveck_compute_w_ntt          BIT_NAMESPACE(polyveck_compute_w_ntt)
#define polyveck_highbits               BIT_NAMESPACE(polyveck_highbits)
#define polyveck_pack_w1                BIT_NAMESPACE(polyveck_pack_w1)
#define polyveck_make_hint              BIT_NAMESPACE(polyveck_make_hint)
#define polyveck_compute_w_hat_prime_ntt BIT_NAMESPACE(polyveck_compute_w_hat_prime_ntt)
#define polyveck_compute_w_prime        BIT_NAMESPACE(polyveck_compute_w_prime)

int poly_sample_S1(poly *a, const uint8_t *seed, uint16_t *nonce);
int poly_challenge(poly *a, const unsigned char challenge[BIT_CHALLENGEBYTES]);
void poly_challenge_to_sparse(sparse_challenge *s, const poly *c);
void poly_cneg(poly *a, uint8_t b);
void poly_add(poly *result, const poly *a, const poly *b);
void poly_add_no_reduce(poly *result, const poly *a, const poly *b);
void poly_add_small(poly *result, const poly *a, const poly *small);
void poly_to_ntt(poly_ntt *result, const poly *a);
void poly_to_ntt_centered(poly_ntt *result, poly *a);
void poly_from_ntt(poly *result, const poly_ntt *a);
#if BIT_VARIANT_COMPACT || BIT_MODE != 512
void poly_from_ntt_inplace(poly *result, poly_ntt *a);
#endif
#if BIT_VARIANT_COMPACT || BIT_MODE == 512
void poly_from_ntt_raw(poly *result, const poly_ntt *a);
#endif
void poly_ntt_basemul_raw(poly_ntt *result, const poly_ntt *a, const poly_ntt *b);
#if !BIT_VARIANT_COMPACT && BIT_MODE == 512 && BIT_BACKEND_REF
void poly_ntt_basemul_acc_raw(poly_ntt *result, const poly_ntt *a, const poly_ntt *b);
void poly_ntt_zero(poly_ntt *result);
#elif BIT_BACKEND_AVX2
void poly_ntt_dot3_raw(poly_ntt *result, const poly_ntt a[BIT_L], const poly_ntt b[BIT_L]);
#endif
void poly_ntt_montgomery_lift(poly_ntt *result);
void poly_mul_challenge_no_reduce(poly *result, const poly *a, const sparse_challenge *c);
void poly_highbits(poly *w1, const poly *w);
void poly_canonicalize(poly *b);
static inline void decompose_hint(poly_coeff_t *highbits, poly_coeff_t r)
{
#if BIT_MODE == 128 && BIT_Q == 7681
    /* Exact for all int16_t inputs [-32768, 32767] with zero 64-bit Barrett multiply. */
    uint32_t val = (uint32_t)reduce_hw_coeff_7681(r);
#else
    uint32_t val = (uint32_t)reduce_barrett(r);
#endif
    uint32_t numerator = val + (BIT_GAMMA2 >> 1);
    int32_t hb =
        (int32_t)(((uint64_t)numerator * BIT_GAMMA2_BARRETT_MULT) >> BIT_GAMMA2_BARRETT_SHIFT);
    int32_t edgecase = (BIT_HINT_MODULUS - (hb + 1)) >> 31;
    hb -= BIT_HINT_MODULUS & edgecase;
    *highbits = (poly_coeff_t)hb;
}
void poly_pack_w1(unsigned char *r, const poly *a);
int poly_reject_highbits_bimodal(const poly *w1, const poly *w0, const sparse_challenge *c);

int poly_matrix_expand_ntt(poly_matrix_ntt *A_ntt, const unsigned char *seed);
int polyvecl_sample_S1(polyvecl *v, const uint8_t *seed, uint16_t *nonce);
int polyveck_sample_S1(polyveck *v, const uint8_t *seed, uint16_t *nonce);
void poly_matrix_mul_vector_ntt(polyveck *result, const poly_matrix_ntt *A_ntt,
                                const polyvecl_ntt *v_ntt);
void polyvecl_to_ntt(polyvecl_ntt *result, const polyvecl *v);
void polyvecy_y1_to_ntt(polyvecl_ntt *result, const polyvecy *y);
#if BIT_VARIANT_COMPACT || BIT_MODE == 512
void polyveck_from_ntt_raw(polyveck *result, const polyveck_ntt *v_ntt);
#endif
#if BIT_VARIANT_COMPACT || BIT_MODE != 512
void polyveck_from_ntt(polyveck *result, polyveck_ntt *v_ntt);
#endif
void polyveck_add_small(polyveck *result, const polyveck *a, const polyveck *small);
void polyveck_canonicalize(polyveck *b);
void polyveck_public_to_ntt(polyveck_ntt *public_ntt, const polyveck *public_vector);
void polyvecl_mul_challenge_no_reduce(polyvecl *result, const polyvecl *v,
                                      const sparse_challenge *c);
void polyveck_mul_challenge_no_reduce(polyveck *result, const polyveck *v,
                                      const sparse_challenge *c);
void polyveck_compute_w_ntt(polyveck *w, const poly_matrix_ntt *A_0_ntt,
                            const polyveck_ntt *b_ntt, const polyvecl_ntt *y1_ntt,
                            const poly_ntt *y0_ntt, const polyvecy *y);
void polyveck_highbits(polyveck *w1, const polyveck *w);
void polyveck_pack_w1(unsigned char *packed, const polyveck *w1);
void polyveck_make_hint(polyveck *h, const polyveck *w1, const polyveck *w,
                        const polyveck *z2, const poly *c, uint8_t b);
void polyveck_compute_w_hat_prime_ntt(polyveck *w_hat_prime, const poly_matrix_ntt *A_0_ntt,
                                      const polyveck_ntt *public_ntt,
                                      const polyvecl_ntt *z1_tail_ntt, const poly_ntt *z0_ntt,
                                      const poly *z0, const poly *c_poly);
void polyveck_compute_w_prime(polyveck *w_prime, const polyveck *w_hat_prime, const polyveck *h);

/* Embedded low-stack streaming matrix operations (avoids storing K*L matrix A on SRAM). */
#if BIT_BACKEND_REF
#define poly_matrix_mul_vector_ntt_stream      BIT_NAMESPACE(poly_matrix_mul_vector_ntt_stream)
#define polyveck_compute_w_ntt_stream          BIT_NAMESPACE(polyveck_compute_w_ntt_stream)
#define polyveck_compute_w_ntt_cache           BIT_NAMESPACE(polyveck_compute_w_ntt_cache)
#define polyveck_compute_w_hat_prime_ntt_stream BIT_NAMESPACE(polyveck_compute_w_hat_prime_ntt_stream)

int poly_matrix_mul_vector_ntt_stream(polyveck *result, const unsigned char *seed_A,
                                      const polyvecl_ntt *v_ntt);
int polyveck_compute_w_ntt_stream(polyveck *w, const unsigned char *seed_A,
                                  const polyveck_ntt *b_ntt, const polyvecl_ntt *y1_ntt,
                                  const poly_ntt *y0_ntt, const polyvecy *y);
int polyveck_compute_w_ntt_cache(polyveck *w, poly_matrix_ntt *A_cache, const unsigned char *seed_A,
                                 const polyveck_ntt *b_ntt, const polyvecl_ntt *y1_ntt,
                                 const poly_ntt *y0_ntt, const polyvecy *y);
int polyveck_compute_w_hat_prime_ntt_stream(polyveck *w_hat_prime, const unsigned char *seed_A,
                                            const polyveck_ntt *public_ntt,
                                            const polyvecl_ntt *z1_tail_ntt,
                                            const poly_ntt *z0_ntt, const poly *z0,
                                            const poly *c_poly);
#endif

/* AVX2 4-way S1 sampling & PSPM precomputed sparse challenge multiplier. */
#if BIT_BACKEND_AVX2
#if BIT_MODE != 512
#define poly_sample_S1_x4         BIT_NAMESPACE(poly_sample_S1_x4)
#define polyvec_sample_S1_keypair BIT_NAMESPACE(polyvec_sample_S1_keypair)
int poly_sample_S1_x4(poly *out[4], size_t count, const uint8_t *seed, uint16_t *nonce);
int polyvec_sample_S1_keypair(polyvecl *s, polyveck *e, const uint8_t *seed, uint16_t *nonce);
#else
#define poly_sample_S1_4x         BIT_NAMESPACE(poly_sample_S1_4x)
int poly_sample_S1_4x(poly *a0, poly *a1, poly *a2, poly *a3, const uint8_t *seed,
                      uint16_t nonce0, uint16_t nonce1, uint16_t nonce2, uint16_t nonce3);
#endif
#define polyvec_prepare_challenge_mul_se        BIT_NAMESPACE(polyvec_prepare_challenge_mul_se)
#define polyvec_mul_challenge_no_reduce_se_pspm BIT_NAMESPACE(polyvec_mul_challenge_no_reduce_se_pspm)
void polyvec_prepare_challenge_mul_se(bit_pspm_se_precomp *table, const polyvecl *s,
                                      const polyveck *e);
void polyvec_mul_challenge_no_reduce_se_pspm(polyvecl *c_s, polyveck *c_e,
                                             const bit_pspm_se_precomp *table,
                                             const sparse_challenge *c);
#endif

#endif /* BIT_INTERNAL_POLY_H */

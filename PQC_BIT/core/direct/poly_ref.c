#include "w1.h"
/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Unified portable C99 ring & module arithmetic across BiT-128, BiT-256, and BiT-512,
 * including streaming single-polynomial matrix-vector products for BIT_LOW_STACK=1.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ct.h"
#include "endian.h"
#include "poly.h"
#include "symmetric.h"
#ifdef BIT_DIRECT_HW_NTT
#include "bit_hw_ntt.h"
#endif

#define ntt_forward         BIT_NAMESPACE(ntt_forward)
#define ntt_inverse         BIT_NAMESPACE(ntt_inverse)
#define ntt_basemul_raw     BIT_NAMESPACE(ntt_basemul_raw)
#define ntt_montgomery_lift BIT_NAMESPACE(ntt_montgomery_lift)

void ntt_forward(poly_coeff_t a[BIT_N]);
void ntt_inverse(poly_coeff_t a[BIT_N]);
void ntt_basemul_raw(poly_coeff_t r[BIT_N], const poly_coeff_t a[BIT_N],
                     const poly_coeff_t b[BIT_N]);
void ntt_montgomery_lift(poly_coeff_t r[BIT_N]);

#if !BIT_VARIANT_COMPACT && BIT_MODE == 512
#define ntt_inverse_raw     BIT_NAMESPACE(ntt_inverse_raw)
#define ntt_basemul_acc_raw BIT_NAMESPACE(ntt_basemul_acc_raw)
void ntt_inverse_raw(int32_t a[BIT_N]);
void ntt_basemul_acc_raw(int32_t r[BIT_N], const int32_t a[BIT_N], const int32_t b[BIT_N]);
#else
#if BIT_VARIANT_COMPACT
#define ntt_inverse_raw     BIT_NAMESPACE(ntt_inverse_raw)
void ntt_inverse_raw(poly_coeff_t a[BIT_N]);
#endif
#define ntt_basemul_add_i32 BIT_NAMESPACE(ntt_basemul_add_i32)
#define ntt_basemul_sub_i32 BIT_NAMESPACE(ntt_basemul_sub_i32)
#define ntt_reduce_acc_modq BIT_NAMESPACE(ntt_reduce_acc_modq)
void ntt_basemul_add_i32(int32_t acc[BIT_N], const poly_coeff_t a[BIT_N],
                         const poly_coeff_t b[BIT_N]);
void ntt_basemul_sub_i32(int32_t acc[BIT_N], const poly_coeff_t a[BIT_N],
                         const poly_coeff_t b[BIT_N]);
void ntt_reduce_acc_modq(poly_coeff_t r[BIT_N], const int32_t acc[BIT_N]);
#endif

static inline int32_t bit_small_sample(uint32_t symbol)
{
#if BIT_SECRET_SYMBOL_BITS == 2
    return (int32_t)(symbol & 1U) - (int32_t)(symbol >> 1);
#elif BIT_SECRET_SYMBOL_WEIGHT == 3
    return (int32_t)((uint32_t)(symbol - 3U) < 3U) - (int32_t)(symbol < 3U);
#else
    return (int32_t)(symbol == 1U) - (int32_t)(symbol == 0U);
#endif
}

#if BIT_SECRET_SYMBOL_BITS == 2
static void unpack_S1(poly_coeff_t *a, const uint8_t *buf)
{
    for (int i = 0; i < BIT_N / 4; i++) {
        uint8_t byte = buf[i];
        a[4 * i + 0] = (poly_coeff_t)bit_small_sample(byte & 3U);
        a[4 * i + 1] = (poly_coeff_t)bit_small_sample((byte >> 2) & 3U);
        a[4 * i + 2] = (poly_coeff_t)bit_small_sample((byte >> 4) & 3U);
        a[4 * i + 3] = (poly_coeff_t)bit_small_sample(byte >> 6);
    }
}
#elif BIT_SECRET_SYMBOL_BITS == 3
static void unpack_S1(poly_coeff_t *a, const uint8_t *buf)
{
    for (int i = 0; i < BIT_N / 8; i++) {
        uint32_t t = load24_le(buf + 3 * i);
        a[8 * i + 0] = (poly_coeff_t)bit_small_sample((t >> 0) & 0x07U);
        a[8 * i + 1] = (poly_coeff_t)bit_small_sample((t >> 3) & 0x07U);
        a[8 * i + 2] = (poly_coeff_t)bit_small_sample((t >> 6) & 0x07U);
        a[8 * i + 3] = (poly_coeff_t)bit_small_sample((t >> 9) & 0x07U);
        a[8 * i + 4] = (poly_coeff_t)bit_small_sample((t >> 12) & 0x07U);
        a[8 * i + 5] = (poly_coeff_t)bit_small_sample((t >> 15) & 0x07U);
        a[8 * i + 6] = (poly_coeff_t)bit_small_sample((t >> 18) & 0x07U);
        a[8 * i + 7] = (poly_coeff_t)bit_small_sample((t >> 21) & 0x07U);
    }
}
#elif BIT_SECRET_SYMBOL_BITS == 4
static void unpack_S1(poly_coeff_t *a, const uint8_t *buf)
{
    for (int i = 0; i < BIT_N / 2; i++) {
        uint8_t t = buf[i];
        a[2 * i + 0] = (poly_coeff_t)bit_small_sample(t & 0x0FU);
        a[2 * i + 1] = (poly_coeff_t)bit_small_sample(t >> 4);
    }
}
#elif BIT_SECRET_SYMBOL_BITS == 6
static void unpack_S1(poly_coeff_t *a, const uint8_t *buf)
{
    for (int i = 0; i < BIT_N / 4; i++) {
        uint32_t t = load24_le(buf + 3 * i);
        a[4 * i + 0] = (poly_coeff_t)bit_small_sample((t >> 0) & 0x3FU);
        a[4 * i + 1] = (poly_coeff_t)bit_small_sample((t >> 6) & 0x3FU);
        a[4 * i + 2] = (poly_coeff_t)bit_small_sample((t >> 12) & 0x3FU);
        a[4 * i + 3] = (poly_coeff_t)bit_small_sample((t >> 18) & 0x3FU);
    }
}
#else
#error "Unsupported BIT_SECRET_SYMBOL_BITS"
#endif

int poly_sample_S1(poly *a, const uint8_t *seed, uint16_t *nonce)
{
    uint8_t buf[BIT_SAMPLE_S1_BUFLEN];

    if (bit_xof256_dom_nonce(BIT_DOM_EXPAND_S, buf, sizeof(buf), seed, BIT_KEYGEN_RHO_BYTES,
                             *nonce) != 0) {
        bit_zeroize(buf, sizeof(buf));
        return -1;
    }
    *nonce = (uint16_t)(*nonce + 1U);
    unpack_S1(a->coeffs, buf);
    bit_zeroize(buf, sizeof(buf));
    return 0;
}

int polyvecl_sample_S1(polyvecl *v, const uint8_t *seed, uint16_t *nonce)
{
    for (size_t i = 0; i < BIT_L; i++)
        if (poly_sample_S1(&v->vec[i], seed, nonce) != 0)
            return -1;
    return 0;
}

int polyveck_sample_S1(polyveck *v, const uint8_t *seed, uint16_t *nonce)
{
    for (size_t i = 0; i < BIT_K; i++)
        if (poly_sample_S1(&v->vec[i], seed, nonce) != 0)
            return -1;
    return 0;
}

/* ==========================================================================
 * Matrix A Rejection Sampling
 * ========================================================================== */
#if BIT_MODE == 512
#define MATRIX_XOF_BUFFER_SIZE (4 * BIT_XOF128_RATE)
#else
#define MATRIX_XOF_BUFFER_SIZE (3 * BIT_XOF128_RATE)
#endif

typedef struct {
    bit_xof128_state st;
    unsigned char buf[MATRIX_XOF_BUFFER_SIZE];
} poly_uniform_ws;

static int poly_uniform_ntt_ws(poly_ntt *a, const unsigned char *seed, size_t row, size_t col,
                               poly_uniform_ws *ws)
{
    unsigned char *buf = ws->buf;
    unsigned char msg[BIT_DOMAIN_BYTES + BIT_SEEDBYTES + 2];
    bit_xof128_state *st = &ws->st;
    size_t ctr = 0;

    bit_write_domain(msg, BIT_DOM_EXPAND_A);
    memcpy(msg + BIT_DOMAIN_BYTES, seed, BIT_SEEDBYTES);
    msg[BIT_DOMAIN_BYTES + BIT_SEEDBYTES] = (unsigned char)col;
    msg[BIT_DOMAIN_BYTES + BIT_SEEDBYTES + 1] = (unsigned char)row;

    bit_xof128_init(st, msg, sizeof(msg));
    while (ctr < BIT_N) {
        if (bit_xof128_squeeze(st, buf, sizeof(ws->buf)) != 0) {
            bit_xof128_zeroize(st);
            return -1;
        }
        /* Eight 13-bit candidates occupy exactly 13 bytes. Restart at each
         * three-block boundary, just as in the std/128 ExpandA transcript. */
        BIT_STATIC_ASSERT(BIT_MATRIX_COEFF_BITS == 13 && BIT_MATRIX_REJECT_LIMIT == BIT_Q,
                          expand_a_std128);
        size_t pos = 0;
        for (; pos + 13 <= sizeof(ws->buf) && ctr <= BIT_N - 8; pos += 13) {
            const uint32_t w0 = load32_le(buf + pos);
            const uint32_t w1 = load32_le(buf + pos + 4);
            const uint32_t w2 = load32_le(buf + pos + 8);
            const uint32_t w3 = (uint32_t)buf[pos + 12];
            const uint32_t candidates[8] = {
                w0, w0 >> 13, (w0 >> 26) | (w1 << 6), w1 >> 7,
                (w1 >> 20) | (w2 << 12), w2 >> 1, w2 >> 14, (w2 >> 27) | (w3 << 5)
            };
            for (size_t i = 0; i < 8; ++i) {
                const uint32_t c = candidates[i] & 8191U;
                a->coeffs[ctr] = (poly_coeff_t)c;
                ctr += (size_t)(c < BIT_Q);
            }
        }
        /* Process complete candidates in the final partial group. */
        for (size_t bit = pos * 8; bit + 13 <= sizeof(ws->buf) * 8 && ctr < BIT_N; bit += 13) {
            const size_t byte = bit / 8;
            uint32_t word = load16_le(buf + byte);
            if ((bit & 7U) > 3)
                word |= (uint32_t)buf[byte + 2] << 16;
            const uint32_t candidate = (word >> (bit & 7U)) & 8191U;
            if (candidate < BIT_Q)
                a->coeffs[ctr++] = (poly_coeff_t)candidate;
        }
    }
    bit_xof128_zeroize(st);
    return 0;
}

static int poly_uniform_ntt(poly_ntt *a, const unsigned char *seed, size_t row, size_t col)
{
    poly_uniform_ws *ws = (poly_uniform_ws *)malloc(sizeof(*ws));
    if (ws == NULL)
        return -1;
    int rc = poly_uniform_ntt_ws(a, seed, row, col, ws);
    free(ws);
    return rc;
}

int poly_matrix_expand_ntt(poly_matrix_ntt *A_ntt, const unsigned char *seed)
{
    for (size_t i = 0; i < BIT_K; ++i)
        for (size_t j = 0; j < BIT_L; ++j)
            if (poly_uniform_ntt(&A_ntt->vec[i].vec[j], seed, i, j) != 0)
                return -1;
    return 0;
}

/* ==========================================================================
 * Polynomial NTT & Pointwise Operations
 * ========================================================================== */
static inline void poly_to_ntt_impl(poly_ntt *result, const poly *a, poly *centered)
{
    for (int i = 0; i < BIT_N; i++) {
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
        poly_ucoeff_t u = reduce_hw_coeff_7681(a->coeffs[i]);
#else
        poly_ucoeff_t u = reduce_barrett(a->coeffs[i]);
#endif
        result->coeffs[i] = (poly_coeff_t)u;
        if (centered != NULL)
            centered->coeffs[i] = reduce_to_signed(u);
    }
#ifdef BIT_DIRECT_HW_NTT
    bit_hw_ntt_forward(result->coeffs);
#else
    ntt_forward(result->coeffs);
#endif
}

void poly_to_ntt(poly_ntt *result, const poly *a)
{
    poly_to_ntt_impl(result, a, NULL);
}

void poly_to_ntt_centered(poly_ntt *result, poly *a)
{
    poly_to_ntt_impl(result, a, a);
}

void poly_from_ntt(poly *result, const poly_ntt *a)
{
    poly_ntt tmp = *a;
#ifdef BIT_DIRECT_HW_NTT
    bit_hw_ntt_inverse(tmp.coeffs);
#else
    ntt_inverse(tmp.coeffs);
#endif
    for (int i = 0; i < BIT_N; i++)
        result->coeffs[i] = reduce_to_signed((poly_ucoeff_t)tmp.coeffs[i]);
}

#if BIT_VARIANT_COMPACT || BIT_MODE != 512
void poly_from_ntt_inplace(poly *result, poly_ntt *a)
{
#ifdef BIT_DIRECT_HW_NTT
    bit_hw_ntt_inverse(a->coeffs);
#else
    ntt_inverse(a->coeffs);
#endif
    for (int i = 0; i < BIT_N; i++)
        result->coeffs[i] = reduce_to_signed((poly_ucoeff_t)a->coeffs[i]);
}
#endif

#if BIT_VARIANT_COMPACT || BIT_MODE == 512
static inline void poly_from_ntt_raw_inplace(poly *result, poly_ntt *a)
{
    ntt_inverse_raw(a->coeffs);
    for (int i = 0; i < BIT_N; i++)
        result->coeffs[i] = reduce_to_signed((poly_ucoeff_t)a->coeffs[i]);
}

void poly_from_ntt_raw(poly *result, const poly_ntt *a)
{
    poly_ntt tmp = *a;
    poly_from_ntt_raw_inplace(result, &tmp);
}
#endif

#if !BIT_VARIANT_COMPACT && BIT_MODE == 512
void poly_ntt_basemul_acc_raw(poly_ntt *result, const poly_ntt *a, const poly_ntt *b)
{
    ntt_basemul_acc_raw(result->coeffs, a->coeffs, b->coeffs);
}

void poly_ntt_zero(poly_ntt *result)
{
    memset(result->coeffs, 0, sizeof(result->coeffs));
}
#endif

#if BIT_VARIANT_COMPACT
static inline void poly_from_ntt_product(poly *result, poly_ntt *a)
{
    poly_from_ntt_raw_inplace(result, a);
}
#elif BIT_MODE != 512
static inline void poly_from_ntt_product(poly *result, poly_ntt *a)
{
    poly_from_ntt_inplace(result, a);
}
#endif

void poly_ntt_basemul_raw(poly_ntt *result, const poly_ntt *a, const poly_ntt *b)
{
    ntt_basemul_raw(result->coeffs, a->coeffs, b->coeffs);
}

void poly_ntt_montgomery_lift(poly_ntt *result)
{
    ntt_montgomery_lift(result->coeffs);
}

void poly_add(poly *result, const poly *a, const poly *b)
{
    for (int i = 0; i < BIT_N; i++)
        result->coeffs[i] = reduce_signed_barrett((poly_wide_t)a->coeffs[i] + b->coeffs[i]);
}

void poly_add_no_reduce(poly *result, const poly *a, const poly *b)
{
    for (int i = 0; i < BIT_N; i++)
        result->coeffs[i] = (poly_coeff_t)((int32_t)a->coeffs[i] + b->coeffs[i]);
}

void poly_add_small(poly *result, const poly *a, const poly *small)
{
#if BIT_MODE == 512
    for (int i = 0; i < BIT_N; i++) {
        int32_t val = a->coeffs[i] + small->coeffs[i];
        val += BIT_Q & ((val + BIT_Q_HALF) >> 31);
        val -= BIT_Q & ((BIT_Q_HALF - val) >> 31);
        result->coeffs[i] = val;
    }
#else
    for (int i = 0; i < BIT_N; i++)
        result->coeffs[i] = reduce_signed_barrett((int32_t)a->coeffs[i] + small->coeffs[i]);
#endif
}

void poly_highbits(poly *w1, const poly *w)
{
    for (int i = 0; i < BIT_N; i++)
        decompose_hint(&w1->coeffs[i], w->coeffs[i]);
}

void poly_pack_w1(unsigned char *r, const poly *a)
{
#if BIT_W1_BITS == 6
    for (int i = 0; i < BIT_N; i += 4, r += 3) {
        uint32_t word = (uint32_t)a->coeffs[i] | ((uint32_t)a->coeffs[i + 1] << 6) |
                        ((uint32_t)a->coeffs[i + 2] << 12) | ((uint32_t)a->coeffs[i + 3] << 18);
        store16_le(r, (uint16_t)word);
        r[2] = (uint8_t)(word >> 16);
    }
#elif BIT_W1_BITS == 5
    for (unsigned i = 0; i < BIT_N; i += 8, r += 5)
        store40(r, pack4(a->coeffs + i), pack4(a->coeffs + i + 4));
#elif BIT_W1_BITS == 4
    for (int i = 0; i < BIT_N; i += 2)
        *r++ = (uint8_t)(((uint32_t)a->coeffs[i] & 0x0FU) |
                         (((uint32_t)a->coeffs[i + 1] & 0x0FU) << 4));
#else
#error "Unsupported BIT_W1_BITS for ref"
#endif
}

void poly_challenge_to_sparse(sparse_challenge *s, const poly *c)
{
    int ctr = 0;
    s->bflip = 0;
    for (int i = 0; i < BIT_N; i++) {
        if (c->coeffs[i] != 0) {
            s->pos[ctr] = (sparse_pos_t)i;
            s->sign[ctr] = (int8_t)c->coeffs[i];
            if (++ctr == BIT_TAU)
                break;
        }
    }
}

void poly_cneg(poly *a, uint8_t b)
{
    const int32_t mask = -(int32_t)b;
    for (int i = 0; i < BIT_N; i++)
        a->coeffs[i] = (poly_coeff_t)(((int32_t)a->coeffs[i] ^ mask) - mask);
}

/* ==========================================================================
 * Module Vector & Matrix Operations (Cached & Low-Stack Streaming)
 * ========================================================================== */
#if BIT_VARIANT_COMPACT || BIT_MODE == 512
void polyveck_from_ntt_raw(polyveck *result, const polyveck_ntt *v_ntt)
{
    for (int i = 0; i < BIT_K; i++)
        poly_from_ntt_raw(&result->vec[i], &v_ntt->vec[i]);
}
#endif
#if BIT_VARIANT_COMPACT || BIT_MODE != 512
void polyveck_from_ntt(polyveck *result, polyveck_ntt *v_ntt)
{
    for (int i = 0; i < BIT_K; i++)
        poly_from_ntt_inplace(&result->vec[i], &v_ntt->vec[i]);
}
#endif

enum row_operation {
    ROW_PRODUCT,
    ROW_SIGN,
    ROW_VERIFY
};

#if !(defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128)
#if !BIT_VARIANT_COMPACT && BIT_MODE == 512
typedef poly_ntt row_accumulator;
#else
typedef struct { int32_t coeffs[BIT_N]; } row_accumulator;
#endif

static inline void matrix_row_add(row_accumulator *acc, const poly_ntt *a, const poly_ntt *v)
{
#if !BIT_VARIANT_COMPACT && BIT_MODE == 512
    poly_ntt_basemul_acc_raw(acc, a, v);
#elif defined(BIT_DIRECT_HW_NTT)
    poly_ntt term;
    bit_hw_ntt_product(term.coeffs, a->coeffs, v->coeffs);
    for (size_t j = 0; j < BIT_N; ++j)
        acc->coeffs[j] += term.coeffs[j];
#else
    ntt_basemul_add_i32(acc->coeffs, a->coeffs, v->coeffs);
#endif
}

static inline void matrix_row_finish(poly *out, row_accumulator *acc, enum row_operation operation,
                                     const poly_ntt *b, const poly_ntt *v0)
{
#if !BIT_VARIANT_COMPACT && BIT_MODE == 512
    if (operation != ROW_PRODUCT) {
        poly_ntt term;
        poly_ntt_basemul_raw(&term, b, v0);
        /* The signing and verification products use their respective residue ranges. */
        if (operation == ROW_SIGN) {
            for (size_t j = 0; j < BIT_N; ++j)
                acc->coeffs[j] = reduce_modq(acc->coeffs[j] - term.coeffs[j] + BIT_Q);
        } else {
            for (size_t j = 0; j < BIT_N; ++j)
                acc->coeffs[j] = reduce_signed_modq((int32_t)acc->coeffs[j] - term.coeffs[j]);
        }
    }
    poly_from_ntt_raw(out, acc);
#else
    poly_ntt row;
#ifdef BIT_DIRECT_HW_NTT
    if (operation != ROW_PRODUCT) {
        bit_hw_ntt_product(row.coeffs, b->coeffs, v0->coeffs);
        for (size_t j = 0; j < BIT_N; ++j)
            acc->coeffs[j] -= row.coeffs[j];
    }
    bit_hw_ntt_reduce_product_row(row.coeffs, acc->coeffs);
#else
    if (operation != ROW_PRODUCT)
        ntt_basemul_sub_i32(acc->coeffs, b->coeffs, v0->coeffs);
    ntt_reduce_acc_modq(row.coeffs, acc->coeffs);
#endif
    poly_from_ntt_product(out, &row);
#endif
}

static inline void matrix_row_ntt(poly *out, const polyvecl_ntt *row, const polyvecl_ntt *v,
                                  enum row_operation operation, const poly_ntt *b,
                                  const poly_ntt *v0)
{
    row_accumulator acc = {0};
    for (size_t j = 0; j < BIT_L; ++j)
        matrix_row_add(&acc, &row->vec[j], &v->vec[j]);
    matrix_row_finish(out, &acc, operation, b, v0);
}

static inline int matrix_row_ntt_stream(poly *out, polyvecl_ntt *cache, const unsigned char *seed,
                                        size_t i, const polyvecl_ntt *v, enum row_operation operation,
                                        const poly_ntt *b, const poly_ntt *v0)
{
    row_accumulator acc = {0};
    poly_ntt entry;
    for (size_t j = 0; j < BIT_L; ++j) {
        poly_ntt *dst = cache != NULL ? &cache->vec[j] : &entry;
        if (poly_uniform_ntt(dst, seed, i, j) != 0)
            return -1;
        matrix_row_add(&acc, dst, &v->vec[j]);
    }
    matrix_row_finish(out, &acc, operation, b, v0);
#ifdef BIT_DIRECT_HW_NTT
    if (bit_hw_ntt_failed())
        return -1;
#endif
    return 0;
}
#endif /* !(BIT_DIRECT_HW_NTT && BIT_MODE == 128) */

#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
static void matrix_mul_resident_cached(polyveck *out, const poly_matrix_ntt *A_ntt, int has_b)
{
    for (size_t i = 0; i < BIT_K; ++i) {
        for (size_t j = 0; j < BIT_L; ++j)
            bit_hw_ntt_row_acc_slot(j == 0U, A_ntt->vec[i].vec[j].coeffs, 9U + (unsigned)j);
        bit_hw_ntt_row_finish_start(has_b ? (int)(6U + i) : -1);
        if (i > 0U)
            bit_hw_ntt_row_scale_signed(out->vec[i - 1U].coeffs);
        bit_hw_ntt_row_finish_read(out->vec[i].coeffs);
    }
    bit_hw_ntt_row_scale_signed(out->vec[BIT_K - 1U].coeffs);
}

static int matrix_mul_resident_stream(polyveck *out, poly_matrix_ntt *A_cache,
                                      const unsigned char *seed_A, int has_b)
{
    struct {
        poly_uniform_ws xof;
        poly_ntt entry;
    } *ws = malloc(A_cache != NULL ? sizeof(ws->xof) : sizeof(*ws));
    if (ws == NULL)
        return -1;
    for (size_t i = 0; i < BIT_K; ++i) {
        polyvecl_ntt *row = A_cache != NULL ? &A_cache->vec[i] : NULL;
        for (size_t j = 0; j < BIT_L; ++j) {
            poly_ntt *dst = row != NULL ? &row->vec[j] : &ws->entry;
            if (poly_uniform_ntt_ws(dst, seed_A, i, j, &ws->xof) != 0) {
                free(ws);
                return -1;
            }
            bit_hw_ntt_row_acc_slot(j == 0U, dst->coeffs, 9U + (unsigned)j);
        }
        bit_hw_ntt_row_finish_start(has_b ? (int)(6U + i) : -1);
        if (i > 0U)
            bit_hw_ntt_row_scale_signed(out->vec[i - 1U].coeffs);
        bit_hw_ntt_row_finish_read(out->vec[i].coeffs);
    }
    bit_hw_ntt_row_scale_signed(out->vec[BIT_K - 1U].coeffs);
    free(ws);
    return bit_hw_ntt_failed() ? -1 : 0;
}
#endif

void poly_matrix_mul_vector_ntt(polyveck *result, const poly_matrix_ntt *A_ntt,
                                const polyvecl_ntt *v_ntt)
{
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    (void)v_ntt;
    matrix_mul_resident_cached(result, A_ntt, 0);
#else
    for (size_t i = 0; i < BIT_K; ++i)
        matrix_row_ntt(&result->vec[i], &A_ntt->vec[i], v_ntt, ROW_PRODUCT, NULL, NULL);
#endif
}

int poly_matrix_mul_vector_ntt_stream(polyveck *result, const unsigned char *seed_A,
                                      const polyvecl_ntt *v_ntt)
{
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    (void)v_ntt;
    return matrix_mul_resident_stream(result, NULL, seed_A, 0);
#else
    for (size_t i = 0; i < BIT_K; ++i)
        if (matrix_row_ntt_stream(&result->vec[i], NULL, seed_A, i, v_ntt, ROW_PRODUCT,
                                  NULL, NULL) != 0)
            return -1;
    return 0;
#endif
}

void polyveck_public_to_ntt(polyveck_ntt *b_ntt, const polyveck *b)
{
#if BIT_MODE == 512
    poly tmp;
    for (int i = 0; i < BIT_K; i++) {
        for (int j = 0; j < BIT_N; j++) {
            int32_t value = b->vec[i].coeffs[j];
            tmp.coeffs[j] = value - (BIT_Q & ((BIT_Q_HALF - value) >> 31));
        }
        poly_to_ntt(&b_ntt->vec[i], &tmp);
    }
#elif defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    (void)b_ntt;
    bit_hw_ntt_load_b((const int16_t (*)[BIT_N])b->vec);
#else
    for (int i = 0; i < BIT_K; i++)
        poly_to_ntt(&b_ntt->vec[i], &b->vec[i]);
#endif
}

#if BIT_MODE == 128 && BIT_Q == 7681
/* Exact UB-free mod 7681 for all s in [-32768, 32767] (verified on all 65,536 int16 inputs). */
static inline uint32_t reduce_u7681_i16(int32_t s)
{
    uint32_t u = (uint32_t)(s + 5 * BIT_Q);
    return u - ((u * 8737U) >> 26) * BIT_Q;
}

static inline int16_t reduce_s7681_i16(int32_t s)
{
    uint32_t u = (uint32_t)(s + 5 * BIT_Q);
    return (int16_t)((int32_t)u - (int32_t)(((u * 8737U + (1U << 25)) >> 26) * BIT_Q));
}
#endif

static void finish_w_from_ntt(polyveck *w, const polyvecy *y)
{
    for (int j = 0; j < BIT_N; j++) {
        int32_t val = (int32_t)w->vec[0].coeffs[j] + (int32_t)y->vec[1 + BIT_L].coeffs[j];
        int32_t q_hat_y0 = (int32_t)y->vec[0].coeffs[j] * BIT_Q_HAT_MINUS;
        w->vec[0].coeffs[j] = reduce_signed_barrett(val + q_hat_y0);
    }
    for (int i = 1; i < BIT_K; i++) {
        poly_coeff_t *wc = w->vec[i].coeffs;
        const poly_coeff_t *yc = y->vec[1 + BIT_L + i].coeffs;
        for (int j = 0; j < BIT_N; j++) {
            /* w in [-3840, 3840], y in [-8100, 8100] => sum in [-11940, 11940]. */
#if BIT_MODE == 128 && BIT_Q == 7681
            wc[j] = reduce_s7681_i16((int32_t)wc[j] + (int32_t)yc[j]);
#else
            wc[j] = reduce_to_signed(reduce_hw_coeff_7681((int16_t)(wc[j] + yc[j])));
#endif
        }
    }
}

void polyveck_compute_w_ntt(polyveck *w, const poly_matrix_ntt *A_0_ntt, const polyveck_ntt *b_ntt,
                            const polyvecl_ntt *y1_ntt, const poly_ntt *y0_ntt, const polyvecy *y)
{
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    (void)b_ntt;
    (void)y1_ntt;
    (void)y0_ntt;
    matrix_mul_resident_cached(w, A_0_ntt, 1);
#else
    for (size_t i = 0; i < BIT_K; ++i)
        matrix_row_ntt(&w->vec[i], &A_0_ntt->vec[i], y1_ntt, ROW_SIGN, &b_ntt->vec[i], y0_ntt);
#endif
    finish_w_from_ntt(w, y);
}

static int compute_w_ntt_stream_impl(polyveck *w, poly_matrix_ntt *A_cache,
                                     const unsigned char *seed_A, const polyveck_ntt *b_ntt,
                                     const polyvecl_ntt *y1_ntt, const poly_ntt *y0_ntt,
                                     const polyvecy *y)
{
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    (void)b_ntt;
    (void)y1_ntt;
    (void)y0_ntt;
    if (matrix_mul_resident_stream(w, A_cache, seed_A, 1) != 0)
        return -1;
#else
    for (size_t i = 0; i < BIT_K; ++i) {
        polyvecl_ntt *row = A_cache != NULL ? &A_cache->vec[i] : NULL;
        if (matrix_row_ntt_stream(&w->vec[i], row, seed_A, i, y1_ntt, ROW_SIGN, &b_ntt->vec[i],
                                  y0_ntt) != 0)
            return -1;
    }
#endif
    finish_w_from_ntt(w, y);
    return 0;
}

int polyveck_compute_w_ntt_stream(polyveck *w, const unsigned char *seed_A,
                                  const polyveck_ntt *b_ntt, const polyvecl_ntt *y1_ntt,
                                  const poly_ntt *y0_ntt, const polyvecy *y)
{
    return compute_w_ntt_stream_impl(w, NULL, seed_A, b_ntt, y1_ntt, y0_ntt, y);
}

int polyveck_compute_w_ntt_cache(polyveck *w, poly_matrix_ntt *A_cache, const unsigned char *seed_A,
                                 const polyveck_ntt *b_ntt, const polyvecl_ntt *y1_ntt,
                                 const poly_ntt *y0_ntt, const polyvecy *y)
{
    return compute_w_ntt_stream_impl(w, A_cache, seed_A, b_ntt, y1_ntt, y0_ntt, y);
}

void polyveck_make_hint(polyveck *h, const polyveck *w1, const polyveck *w,
                        const polyveck *z2, const poly *c, uint8_t b)
{
    const int32_t add_c_mask = -(int32_t)(1U - b);

#if BIT_MODE == 128 && BIT_Q == 7681
    {
        const poly_coeff_t *w0 = w->vec[0].coeffs;
        const poly_coeff_t *z0 = z2->vec[0].coeffs;
        const poly_coeff_t *cc = c->coeffs;
        const poly_coeff_t *w10 = w1->vec[0].coeffs;
        poly_coeff_t *h0 = h->vec[0].coeffs;
        for (int j = 0; j < BIT_N; j++) {
            int32_t w_hat_val = (int32_t)w0[j] - (int32_t)z0[j] + ((int32_t)cc[j] & add_c_mask);
            uint32_t val = reduce_u7681_i16(w_hat_val);
            int32_t hb = (int32_t)(((uint64_t)(val + (BIT_GAMMA2 >> 1)) * BIT_GAMMA2_BARRETT_MULT) >>
                                   BIT_GAMMA2_BARRETT_SHIFT);
            int32_t h_val = (int32_t)w10[j] - hb;
            h_val += (h_val >> 31) & BIT_HINT_MODULUS;
            h_val -= BIT_HINT_MODULUS & ((BIT_HINT_MODULUS / 2 - h_val) >> 31);
            h0[j] = (poly_coeff_t)h_val;
        }
    }
    for (int i = 1; i < BIT_K; i++) {
        const poly_coeff_t *wi = w->vec[i].coeffs;
        const poly_coeff_t *zi = z2->vec[i].coeffs;
        const poly_coeff_t *w1i = w1->vec[i].coeffs;
        poly_coeff_t *hi = h->vec[i].coeffs;
        for (int j = 0; j < BIT_N; j++) {
            uint32_t val = reduce_u7681_i16((int32_t)wi[j] - (int32_t)zi[j]);
            int32_t hb = (int32_t)(((uint64_t)(val + (BIT_GAMMA2 >> 1)) * BIT_GAMMA2_BARRETT_MULT) >>
                                   BIT_GAMMA2_BARRETT_SHIFT);
            int32_t h_val = (int32_t)w1i[j] - hb;
            h_val += (h_val >> 31) & BIT_HINT_MODULUS;
            h_val -= BIT_HINT_MODULUS & ((BIT_HINT_MODULUS / 2 - h_val) >> 31);
            hi[j] = (poly_coeff_t)h_val;
        }
    }
#else
    for (int i = 0; i < BIT_K; i++) {
        for (int j = 0; j < BIT_N; j++) {
            int32_t w_hat_val = (int32_t)w->vec[i].coeffs[j] - z2->vec[i].coeffs[j];
            if (i == 0)
                w_hat_val += (int32_t)c->coeffs[j] & add_c_mask;

            poly_coeff_t hb_w_hat;
            decompose_hint(&hb_w_hat, (poly_coeff_t)w_hat_val);

            int32_t h_val = (int32_t)w1->vec[i].coeffs[j] - hb_w_hat;
            h_val += (h_val >> 31) & BIT_HINT_MODULUS;
            int32_t over_half = (BIT_HINT_MODULUS / 2 - h_val) >> 31;
            h_val -= BIT_HINT_MODULUS & over_half;
            h->vec[i].coeffs[j] = (poly_coeff_t)h_val;
        }
    }
#endif
}

static void finish_w_hat_prime(polyveck *w_hat_prime, const poly *z0, const poly *c_poly)
{
    for (int j = 0; j < BIT_N; j++) {
        int32_t val = w_hat_prime->vec[0].coeffs[j];
        int32_t z0_c_sum = (int32_t)z0->coeffs[j] + c_poly->coeffs[j];
        val += z0_c_sum * BIT_Q_HAT;
        w_hat_prime->vec[0].coeffs[j] = reduce_signed_barrett(val);
    }
}

void polyveck_compute_w_hat_prime_ntt(polyveck *w_hat_prime, const poly_matrix_ntt *A_0_ntt,
                                      const polyveck_ntt *public_ntt,
                                      const polyvecl_ntt *z1_tail_ntt, const poly_ntt *z0_ntt,
                                      const poly *z0, const poly *c_poly)
{
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    (void)public_ntt;
    (void)z1_tail_ntt;
    (void)z0_ntt;
    matrix_mul_resident_cached(w_hat_prime, A_0_ntt, 1);
#else
    for (size_t i = 0; i < BIT_K; ++i)
        matrix_row_ntt(&w_hat_prime->vec[i], &A_0_ntt->vec[i], z1_tail_ntt, ROW_VERIFY,
                       &public_ntt->vec[i], z0_ntt);
#endif
    finish_w_hat_prime(w_hat_prime, z0, c_poly);
}

int polyveck_compute_w_hat_prime_ntt_stream(polyveck *w_hat_prime, const unsigned char *seed_A,
                                            const polyveck_ntt *public_ntt,
                                            const polyvecl_ntt *z1_tail_ntt,
                                            const poly_ntt *z0_ntt, const poly *z0,
                                            const poly *c_poly)
{
#if defined(BIT_DIRECT_HW_NTT) && BIT_MODE == 128
    (void)public_ntt;
    (void)z1_tail_ntt;
    (void)z0_ntt;
    if (matrix_mul_resident_stream(w_hat_prime, NULL, seed_A, 1) != 0)
        return -1;
#else
    for (size_t i = 0; i < BIT_K; ++i)
        if (matrix_row_ntt_stream(&w_hat_prime->vec[i], NULL, seed_A, i, z1_tail_ntt, ROW_VERIFY,
                                  &public_ntt->vec[i], z0_ntt) != 0)
            return -1;
#endif
    finish_w_hat_prime(w_hat_prime, z0, c_poly);
    return 0;
}

void polyveck_compute_w_prime(polyveck *w_prime, const polyveck *w_hat_prime, const polyveck *h)
{
    for (int i = 0; i < BIT_K; i++) {
        for (int j = 0; j < BIT_N; j++) {
            poly_coeff_t hb;
            decompose_hint(&hb, w_hat_prime->vec[i].coeffs[j]);
            int32_t val = (int32_t)hb + h->vec[i].coeffs[j];
            val += (val >> 31) & BIT_HINT_MODULUS;
            val -= BIT_HINT_MODULUS;
            val += (val >> 31) & BIT_HINT_MODULUS;
            w_prime->vec[i].coeffs[j] = (poly_coeff_t)val;
        }
    }
}

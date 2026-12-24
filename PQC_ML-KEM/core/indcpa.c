#include "indcpa.h"
#include "cbd.h"
#include "params.h"
#include "poly.h"
#include "polyvec.h"
#include "reduce.h"
#include "symmetric.h"
#include "verify.h"
#include "mlkem512_poly.h"
#include "mlkem1024_poly.h"
#include "operator_interface.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/*
 * Logical NTT slot layout (16-bit x 256 coeffs = 512 B/slot, 8 slots used):
 *   0: SLOT_TMP    - PWM7 scratch product / NTT(e[i])
 *   1: SLOT_OPB    - second PWM7 operand (A[i][j], pk[i], or sk[i])
 *   2: SLOT_ACC    - running row accumulator
 *   3..6: SLOT_VEC - resident s_hat[0..K-1] (keypair), r_hat[0..K-1] (enc), or u[i] at slot 3 (dec)
 *   7: SLOT_V      - v_hat / v accumulator (enc)
 *
 * All OP_ntt_* ops (FWD, INV, PWM7, ADD) operate in canonical [0, Q-1] without Montgomery scaling.
 */
#define SLOT_TMP        0U
#define SLOT_OPB        1U
#define SLOT_ACC        2U
#define SLOT_VEC(j)     (3U + (uint32_t)(j))
#define SLOT_V          7U

#define GEN_MATRIX_NBLOCKS ((12 * KYBER_N / 8 * (1 << 12) / KYBER_Q + XOF_BLOCKBYTES) / XOF_BLOCKBYTES)

/* Shared static scratch workspace (1,528 B total; keeps stack frames well under 2 KB). */
static struct {
    poly p0;
    poly p1;
    uint8_t buf[GEN_MATRIX_NBLOCKS * XOF_BLOCKBYTES] MLKEM_ALIGN4;
} g_ws;

static inline unsigned int rej_push(int16_t *r, unsigned int ctr, uint32_t v) {
    if (v < KYBER_Q) {
        r[ctr++] = (int16_t)v;
    }
    return ctr;
}

static unsigned int rej_uniform(int16_t *r,
                                unsigned int len,
                                const uint8_t *buf,
                                unsigned int buflen) {
    unsigned int ctr = 0;
    unsigned int pos = 0;

    if ((((uintptr_t)buf & 3U) == 0U)) {
        while (ctr + 8U <= len && pos + 12U <= buflen) {
            uint32_t w0, w1, w2;
#if defined(__GNUC__) || defined(__clang__)
            memcpy(&w0, __builtin_assume_aligned(buf + pos + 0U, 4), sizeof(w0));
            memcpy(&w1, __builtin_assume_aligned(buf + pos + 4U, 4), sizeof(w1));
            memcpy(&w2, __builtin_assume_aligned(buf + pos + 8U, 4), sizeof(w2));
#else
            memcpy(&w0, buf + pos + 0U, sizeof(w0));
            memcpy(&w1, buf + pos + 4U, sizeof(w1));
            memcpy(&w2, buf + pos + 8U, sizeof(w2));
#endif
            pos += 12U;

            ctr = rej_push(r, ctr, w0 & 0xFFFU);
            ctr = rej_push(r, ctr, (w0 >> 12) & 0xFFFU);
            ctr = rej_push(r, ctr, ((w0 >> 24) | (w1 << 8)) & 0xFFFU);
            ctr = rej_push(r, ctr, (w1 >> 4) & 0xFFFU);
            ctr = rej_push(r, ctr, (w1 >> 16) & 0xFFFU);
            ctr = rej_push(r, ctr, ((w1 >> 28) | (w2 << 4)) & 0xFFFU);
            ctr = rej_push(r, ctr, (w2 >> 8) & 0xFFFU);
            ctr = rej_push(r, ctr, (w2 >> 20) & 0xFFFU);
        }
    }

    while (ctr < len && pos + 3U <= buflen) {
        uint32_t b0 = buf[pos + 0U];
        uint32_t b1 = buf[pos + 1U];
        uint32_t b2 = buf[pos + 2U];
        uint32_t val0 = (b0 | (b1 << 8)) & 0xFFFU;
        uint32_t val1 = ((b1 >> 4) | (b2 << 4)) & 0xFFFU;
        pos += 3U;

        if (val0 < KYBER_Q) {
            r[ctr++] = (int16_t)val0;
        }
        if (ctr < len && val1 < KYBER_Q) {
            r[ctr++] = (int16_t)val1;
        }
    }
    return ctr;
}

static void gen_matrix_poly(poly *a, const uint8_t seed[KYBER_SYMBYTES], uint8_t x, uint8_t y) {
    unsigned int ctr;
    OP_xof_start(OP_ALG_SHAKE128, seed, KYBER_SYMBYTES,
                 (uint32_t)x | ((uint32_t)y << 8), 2U);
    OP_xof_squeeze(g_ws.buf, GEN_MATRIX_NBLOCKS * XOF_BLOCKBYTES, 0);
    ctr = rej_uniform(a->coeffs, KYBER_N, g_ws.buf, GEN_MATRIX_NBLOCKS * XOF_BLOCKBYTES);
    while (ctr < KYBER_N) {
        OP_xof_squeeze(g_ws.buf, XOF_BLOCKBYTES, 0);
        ctr += rej_uniform(a->coeffs + ctr, KYBER_N - ctr, g_ws.buf, XOF_BLOCKBYTES);
    }
}

void gen_matrix(polyvec *a, const uint8_t seed[], int transposed) {
    const unsigned int k = KYBER_K;
    for (unsigned int i = 0; i < k; ++i) {
        for (unsigned int j = 0; j < k; ++j) {
            uint8_t x = transposed ? (uint8_t)i : (uint8_t)j;
            uint8_t y = transposed ? (uint8_t)j : (uint8_t)i;
            gen_matrix_poly(&a[i].vec[j], seed, x, y);
        }
    }
}

static void prf_to_ws(const uint8_t seed[KYBER_SYMBYTES], uint8_t nonce, uint32_t out_bytes) {
    OP_xof_start(OP_ALG_SHAKE256, seed, KYBER_SYMBYTES, (uint32_t)nonce, 1U);
    OP_xof_squeeze(g_ws.buf, out_bytes, 0);
}

static void sample_eta1_modq(poly *r, const uint8_t seed[KYBER_SYMBYTES], uint8_t nonce, uint32_t eta1_bytes) {
    prf_to_ws(seed, nonce, eta1_bytes);
    poly_cbd_eta1_modq(r, g_ws.buf);
}

static inline void compress_u(uint8_t *dst, const poly *src, unsigned int is_1024) {
#if ENABLE_MLKEM_1024
    if (is_1024) {
        mlkem1024_poly_compress_d11(dst, src);
        return;
    }
#else
    (void)is_1024;
#endif
#if ENABLE_MLKEM_512 || ENABLE_MLKEM_768
    mlkem512_poly_compress_d10(dst, src);
#endif
}

static inline void decompress_u(poly *dst, const uint8_t *src, unsigned int is_1024) {
#if ENABLE_MLKEM_1024
    if (is_1024) {
        mlkem1024_poly_decompress_d11(dst, src);
        return;
    }
#else
    (void)is_1024;
#endif
#if ENABLE_MLKEM_512 || ENABLE_MLKEM_768
    mlkem512_poly_decompress_d10(dst, src);
#endif
}

static inline void compress_v(uint8_t *dst, const poly *src, unsigned int is_1024) {
#if ENABLE_MLKEM_1024
    if (is_1024) {
        mlkem1024_poly_compress(dst, src);
        return;
    }
#else
    (void)is_1024;
#endif
#if ENABLE_MLKEM_512 || ENABLE_MLKEM_768
    mlkem512_poly_compress(dst, src);
#endif
}

static inline void decompress_v(poly *dst, const uint8_t *src, unsigned int is_1024) {
#if ENABLE_MLKEM_1024
    if (is_1024) {
        mlkem1024_poly_decompress(dst, src);
        return;
    }
#else
    (void)is_1024;
#endif
#if ENABLE_MLKEM_512 || ENABLE_MLKEM_768
    mlkem512_poly_decompress(dst, src);
#endif
}

void indcpa_keypair_derand(uint8_t pk[],
                           uint8_t sk[],
                           const uint8_t coins[]) {
    const unsigned int k = KYBER_K;
    const uint32_t eta1_bytes = (uint32_t)KYBER_ETA1 * (KYBER_N / 4U);
    uint8_t buf[2 * KYBER_SYMBYTES] MLKEM_ALIGN4;
    const uint8_t *publicseed = buf;
    const uint8_t *noiseseed = buf + KYBER_SYMBYTES;
    int has_prev_pk = 0;

    memcpy(buf, coins, KYBER_SYMBYTES);
    buf[KYBER_SYMBYTES] = (uint8_t)k;
    hash_g(buf, buf, KYBER_SYMBYTES + 1U);

    /* Sample and NTT s[0..k-1] into resident slots 3..3+k-1; pack each s_hat into sk. */
    sample_eta1_modq(&g_ws.p0, noiseseed, 0U, eta1_bytes);
    for (unsigned int j = 0; j < k; ++j) {
        OP_ntt_load(SLOT_VEC(j), g_ws.p0.coeffs);
        OP_ntt_op(OP_NTT_FWD, SLOT_VEC(j), 0U, SLOT_VEC(j), 1);
        if (j > 0U) {
            poly_tobytes(sk + (j - 1U) * KYBER_POLYBYTES, &g_ws.p1);
        }
        if (j + 1U < k) {
            sample_eta1_modq(&g_ws.p0, noiseseed, (uint8_t)(j + 1U), eta1_bytes);
        } else {
            gen_matrix_poly(&g_ws.p0, publicseed, 0U, 0U);
        }
        OP_ntt_wait();
        OP_ntt_store(g_ws.p1.coeffs, SLOT_VEC(j));
    }

    /* Stream A row by row: t_hat[i] = sum_j PWM7(s_hat[j], A[i][j]) + NTT(e[i]). */
    for (unsigned int i = 0; i < k; ++i) {
        for (unsigned int j = 0; j < k; ++j) {
            uint32_t pwm_res = (j == 0U) ? SLOT_ACC : SLOT_TMP;
            OP_ntt_load(SLOT_OPB, g_ws.p0.coeffs);
            OP_ntt_op(OP_NTT_PWM7, SLOT_VEC(j), SLOT_OPB, pwm_res, 1);
            if (i == 0U && j == 0U) {
                poly_tobytes(sk + (k - 1U) * KYBER_POLYBYTES, &g_ws.p1);
            }
            if (j + 1U < k) {
                gen_matrix_poly(&g_ws.p0, publicseed, (uint8_t)(j + 1U), (uint8_t)i);
            } else {
                sample_eta1_modq(&g_ws.p0, noiseseed, (uint8_t)(k + i), eta1_bytes);
            }
            OP_ntt_wait();
            if (j > 0U) {
                OP_ntt_op(OP_NTT_ADD, SLOT_TMP, SLOT_ACC, SLOT_ACC, 1);
                if (has_prev_pk) {
                    poly_tobytes(pk + (i - 1U) * KYBER_POLYBYTES, &g_ws.p1);
                    has_prev_pk = 0;
                }
                OP_ntt_wait();
            }
        }

        OP_ntt_load(SLOT_TMP, g_ws.p0.coeffs);
        OP_ntt_op(OP_NTT_FWD, SLOT_TMP, 0U, SLOT_TMP, 1);
        if (i + 1U < k) {
            gen_matrix_poly(&g_ws.p0, publicseed, 0U, (uint8_t)(i + 1U));
        }
        OP_ntt_wait();

        OP_ntt_op(OP_NTT_ADD, SLOT_TMP, SLOT_ACC, SLOT_ACC, 0);
        OP_ntt_store(g_ws.p1.coeffs, SLOT_ACC);
        has_prev_pk = 1;
    }

    poly_tobytes(pk + (k - 1U) * KYBER_POLYBYTES, &g_ws.p1);
    memcpy(pk + k * KYBER_POLYBYTES, publicseed, KYBER_SYMBYTES);

    verify_zeroize(buf, sizeof(buf));
    verify_zeroize(&g_ws, sizeof(g_ws));
    OP_ntt_clear(3U + k);
}

void indcpa_enc(uint8_t c[],
                const uint8_t m[],
                const uint8_t pk[],
                const uint8_t coins[]) {
    const unsigned int k = KYBER_K;
    const uint32_t eta1_bytes = (uint32_t)KYBER_ETA1 * (KYBER_N / 4U);
    const unsigned int is_1024 = (k == 4U);
    const size_t u_poly_bytes = is_1024 ? 352U : 320U;
    uint8_t seed[KYBER_SYMBYTES] MLKEM_ALIGN4;
    int has_prev_u = 0;

    memcpy(seed, pk + k * KYBER_POLYBYTES, KYBER_SYMBYTES);

    /* Sample r[0..k-1] -> NTT into resident slots 3..3+k-1, accumulate v_hat into SLOT_V. */
    sample_eta1_modq(&g_ws.p0, coins, 0U, eta1_bytes);
    for (unsigned int i = 0; i < k; ++i) {
        uint32_t pwm_res = (i == 0U) ? SLOT_V : SLOT_TMP;
        OP_ntt_load(SLOT_VEC(i), g_ws.p0.coeffs);
        OP_ntt_op(OP_NTT_FWD, SLOT_VEC(i), 0U, SLOT_VEC(i), 1);
        poly_frombytes(&g_ws.p1, pk + i * KYBER_POLYBYTES);
        if (i + 1U < k) {
            sample_eta1_modq(&g_ws.p0, coins, (uint8_t)(i + 1U), eta1_bytes);
        }
        OP_ntt_wait();

        OP_ntt_load(SLOT_OPB, g_ws.p1.coeffs);
        OP_ntt_op(OP_NTT_PWM7, SLOT_VEC(i), SLOT_OPB, pwm_res, 1);
        if (i + 1U == k) {
            gen_matrix_poly(&g_ws.p0, seed, 0U, 0U);
        }
        OP_ntt_wait();
        if (i > 0U) {
            OP_ntt_op(OP_NTT_ADD, SLOT_TMP, SLOT_V, SLOT_V, 0);
        }
    }

    /* Stream A^T row by row: u[i] = INTT(sum_j PWM7(r_hat[j], A^T[i][j])) + e1[i]. */
    for (unsigned int i = 0; i < k; ++i) {
        for (unsigned int j = 0; j < k; ++j) {
            uint32_t pwm_res = (j == 0U) ? SLOT_ACC : SLOT_TMP;
            OP_ntt_load(SLOT_OPB, g_ws.p0.coeffs);
            OP_ntt_op(OP_NTT_PWM7, SLOT_VEC(j), SLOT_OPB, pwm_res, 1);
            if (j + 1U < k) {
                gen_matrix_poly(&g_ws.p0, seed, (uint8_t)i, (uint8_t)(j + 1U));
            } else if (i + 1U < k) {
                gen_matrix_poly(&g_ws.p0, seed, (uint8_t)(i + 1U), 0U);
            }
            OP_ntt_wait();
            if (j > 0U) {
                OP_ntt_op(OP_NTT_ADD, SLOT_TMP, SLOT_ACC, SLOT_ACC, 1);
                if (has_prev_u) {
                    compress_u(c + (i - 1U) * u_poly_bytes, &g_ws.p1, is_1024);
                    has_prev_u = 0;
                }
                OP_ntt_wait();
            }
        }

        OP_ntt_op(OP_NTT_INV, SLOT_ACC, 0U, SLOT_ACC, 1);
        prf_to_ws(coins, (uint8_t)(k + i), KYBER_ETA2 * (KYBER_N / 4U));
        OP_ntt_wait();
        OP_ntt_store(g_ws.p1.coeffs, SLOT_ACC);
        poly_add_cbd_eta2(&g_ws.p1, g_ws.buf);
        has_prev_u = 1;
    }

    /* v = INTT(v_hat) + e2 + frommsg(m), overlapping final u[k-1] compression with INTT(v_hat). */
    OP_ntt_op(OP_NTT_INV, SLOT_V, 0U, SLOT_V, 1);
    compress_u(c + (k - 1U) * u_poly_bytes, &g_ws.p1, is_1024);
    prf_to_ws(coins, (uint8_t)(2U * k), KYBER_ETA2 * (KYBER_N / 4U));
    OP_ntt_wait();
    OP_ntt_store(g_ws.p1.coeffs, SLOT_V);
    poly_add_cbd_eta2_frommsg(&g_ws.p1, g_ws.buf, m);
    compress_v(c + k * u_poly_bytes, &g_ws.p1, is_1024);

    verify_zeroize(seed, sizeof(seed));
    verify_zeroize(&g_ws, sizeof(g_ws));
    OP_ntt_clear(8U);
}

void indcpa_dec(uint8_t m[KYBER_INDCPA_MSGBYTES],
                const uint8_t c[],
                const uint8_t sk[]) {
    const unsigned int k = KYBER_K;
    const unsigned int is_1024 = (k == 4U);
    const size_t u_poly_bytes = is_1024 ? 352U : 320U;
    const uint32_t slot_u = SLOT_VEC(0);

    decompress_u(&g_ws.p0, c, is_1024);
    for (unsigned int i = 0; i < k; ++i) {
        uint32_t pwm_res = (i == 0U) ? SLOT_ACC : SLOT_TMP;
        OP_ntt_load(slot_u, g_ws.p0.coeffs);
        OP_ntt_op(OP_NTT_FWD, slot_u, 0U, slot_u, 1);
        poly_frombytes(&g_ws.p1, sk + i * KYBER_POLYBYTES);
        OP_ntt_wait();

        OP_ntt_load(SLOT_OPB, g_ws.p1.coeffs);
        OP_ntt_op(OP_NTT_PWM7, slot_u, SLOT_OPB, pwm_res, 1);
        if (i + 1U < k) {
            decompress_u(&g_ws.p0, c + (i + 1U) * u_poly_bytes, is_1024);
        } else {
            decompress_v(&g_ws.p0, c + k * u_poly_bytes, is_1024);
        }
        OP_ntt_wait();
        if (i > 0U) {
            OP_ntt_op(OP_NTT_ADD, SLOT_TMP, SLOT_ACC, SLOT_ACC, 0);
        }
    }

    OP_ntt_op(OP_NTT_INV, SLOT_ACC, 0U, SLOT_ACC, 0);
    OP_ntt_store(g_ws.p1.coeffs, SLOT_ACC);

    for (unsigned int j = 0; j < KYBER_N; ++j) {
        int32_t d = (int32_t)g_ws.p0.coeffs[j] - (int32_t)g_ws.p1.coeffs[j];
        g_ws.p1.coeffs[j] = (int16_t)(d + ((d >> 31) & KYBER_Q));
    }
    poly_tomsg(m, &g_ws.p1);

    verify_zeroize(&g_ws, sizeof(g_ws));
    OP_ntt_clear(4U);
}

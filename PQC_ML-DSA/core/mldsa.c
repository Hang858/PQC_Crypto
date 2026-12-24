#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "malloc.h"
#include "fips202.h"
#include "packing.h"
#include "params.h"
#include "poly.h"
#include "polyvec.h"
#include "reduce.h"
#include "rounding.h"
#include "mldsa.h"
#include "operator_interface.h"

mldsa_level_t g_curr_level;

/* TS300V 32-bit 8-layer NTT twiddle table for q = 8380417 (loaded once in MLDSA_init). */
static const uint32_t MLDSA_NTT_OMEGA[256] = {
    3145280U, 1178900U, 8077765U, 7979477U, 7860346U, 5225605U, 3128965U, 3673721U,
    2778361U, 2786597U, 2482323U, 98258U, 1489130U, 7156845U, 7250538U, 3315477U,
    5280346U, 2111106U, 3649559U, 7388895U, 6276727U, 4172715U, 3183590U, 621774U,
    5466552U, 3213292U, 1156628U, 5186547U, 1467841U, 3928017U, 8312137U, 7730072U,
    3315882U, 4191705U, 6726228U, 7780860U, 7961621U, 2562753U, 5721888U, 2287227U,
    7665367U, 476218U, 5555499U, 8204666U, 55312U, 6673450U, 4750683U, 4574614U,
    366281U, 5473964U, 4506873U, 5047102U, 185745U, 5335257U, 4688978U, 6866895U,
    3155343U, 4984175U, 1324350U, 5953122U, 1632277U, 2055153U, 5793910U, 2444221U,
    3474076U, 8225587U, 6358792U, 5059297U, 4560346U, 2411304U, 7497816U, 629951U,
    1420734U, 1863518U, 1769410U, 1293812U, 8330571U, 2307659U, 4133444U, 7072960U,
    1886532U, 7710331U, 1081113U, 4363579U, 3751007U, 6882322U, 2481514U, 7163217U,
    8108043U, 5873285U, 654361U, 1158056U, 4577072U, 5782616U, 3826326U, 3905970U,
    2959472U, 2099244U, 5376657U, 7381271U, 692U, 244699U, 7870774U, 5037726U,
    7012784U, 261754U, 7358694U, 8329640U, 2656214U, 4317856U, 4071139U, 7312289U,
    2621842U, 7277345U, 8167900U, 1280512U, 5854835U, 4187436U, 7746253U, 6044383U,
    3555577U, 4165444U, 7843942U, 8096033U, 3881147U, 4653343U, 5312002U, 5166816U,
    5925163U, 5029118U, 5797732U, 1107208U, 1780990U, 689784U, 4282927U, 3872657U,
    1444556U, 7501847U, 2075796U, 4637934U, 4135203U, 465036U, 5480942U, 4402200U,
    4466170U, 5004921U, 3418756U, 4988670U, 7995327U, 7045771U, 7855965U, 515612U,
    4049025U, 1260652U, 7888387U, 7644863U, 337254U, 5491444U, 6011415U, 8062344U,
    5112165U, 6813573U, 8211382U, 4909121U, 3327308U, 602497U, 7490932U, 3669605U,
    3579900U, 5148871U, 745193U, 1983926U, 4777349U, 7876135U, 6193218U, 7619690U,
    5178901U, 281427U, 6195555U, 6229871U, 7155139U, 160149U, 6969774U, 3388123U,
    241059U, 4864261U, 210041U, 2203701U, 3659384U, 7484316U, 8039243U, 2326326U,
    5872486U, 5136771U, 1007766U, 2466455U, 7749137U, 3285744U, 3177592U, 6469476U,
    1562853U, 6764841U, 1021440U, 5339846U, 4804549U, 5965233U, 5247044U, 4262137U,
    5206298U, 6978039U, 1216847U, 6413683U, 5268343U, 5290403U, 657619U, 3254735U,
    212147U, 4716529U, 7358121U, 2011254U, 3548147U, 5001695U, 3215878U, 364721U,
    476293U, 971669U, 5691013U, 4215U, 1213076U, 1556080U, 3300440U, 6554577U,
    7719030U, 6312244U, 2328819U, 3172506U, 5211707U, 1685017U, 4971800U, 4785024U,
    3620510U, 2191111U, 4576464U, 7166197U, 5895347U, 7710433U, 2905969U, 2956311U,
    6276650U, 2680125U, 6546446U, 4299868U, 7132504U, 3164538U, 1296219U, 6578088U
};

int32_t MLDSA_init(void) {
    static const op_ntt_cfg_t cfg = {
        MLDSA_NTT_OMEGA,
        256U,
        Q,
        N,
        8U,
        32U,
        13U
    };
    return OP_ntt_init(&cfg);
}

#define MLDSA_OP_CHECK(expr)   do { if ((expr) != OP_SUCCESS) goto fail; } while (0)
#define MLDSA_NTT_START(op, a, b, r) \
    do { MLDSA_OP_CHECK(OP_ntt_op((op), (a), (b), (r), 1)); op_active = 1; } while (0)
#define MLDSA_NTT_WAIT() \
    do { op_active = 0; MLDSA_OP_CHECK(OP_ntt_wait()); } while (0)

/* Cache 24-bit packed matrix A_hat across rejection retries inside Sign when K*L <= 16
 * (ML-DSA-44: 16 * 768 B = 12 KB, keeping total ML-DSA-44 RAM strictly under 40 KB). */
#ifndef MLDSA_CACHE_A_IN_SIGN
#define MLDSA_CACHE_A_IN_SIGN 1
#endif
#define MLDSA_A_CACHE_MAX_POLYS 16U

#define POLY24_WORDS ((N * 3U) / 4U)
#define ALIGN_UP_8(x) (((size_t)(x) + 7U) & ~(size_t)7U)

static void poly_pack24(uint32_t out[POLY24_WORDS], const poly *a) {
    unsigned int i;
    for (i = 0; i < N / 4U; ++i) {
        uint32_t c0 = (uint32_t)a->coeffs[4U * i + 0U] & 0xFFFFFFU;
        uint32_t c1 = (uint32_t)a->coeffs[4U * i + 1U] & 0xFFFFFFU;
        uint32_t c2 = (uint32_t)a->coeffs[4U * i + 2U] & 0xFFFFFFU;
        uint32_t c3 = (uint32_t)a->coeffs[4U * i + 3U] & 0xFFFFFFU;
        out[3U * i + 0U] = c0 | (c1 << 24);
        out[3U * i + 1U] = (c1 >> 8) | (c2 << 16);
        out[3U * i + 2U] = (c2 >> 16) | (c3 << 8);
    }
}

static void poly_unpack24(poly *out, const uint32_t in[POLY24_WORDS]) {
    unsigned int i;
    for (i = 0; i < N / 4U; ++i) {
        uint32_t w0 = in[3U * i + 0U];
        uint32_t w1 = in[3U * i + 1U];
        uint32_t w2 = in[3U * i + 2U];
        out->coeffs[4U * i + 0U] = (int32_t)(w0 & 0xFFFFFFU);
        out->coeffs[4U * i + 1U] = (int32_t)((w0 >> 24) | ((w1 & 0xFFFFU) << 8));
        out->coeffs[4U * i + 2U] = (int32_t)((w1 >> 16) | ((w2 & 0xFFU) << 16));
        out->coeffs[4U * i + 3U] = (int32_t)(w2 >> 8);
    }
}

/* Branchless copy + caddq from src -> dst (maps (-Q, Q) to [0, Q-1] for OP_ntt). */
static inline void poly_copy_caddq(poly *dst, const poly *src) {
    unsigned int i;
    for (i = 0; i < N; ++i) {
        dst->coeffs[i] = caddq(src->coeffs[i]);
    }
}

int MLDSA_crypto_sign_keypair_seed(mldsa_level_t level, uint8_t *pk, uint8_t *sk, const uint8_t seed[32]) {
    if (!mldsa_level_valid(level) || pk == NULL || sk == NULL || seed == NULL) {
        return -1;
    }
    g_curr_level = level;
    const uint32_t k_dim = K;
    const uint32_t l_dim = L;
    const uint32_t eta_bytes = POLYETA_PACKEDBYTES;
    const int use_slot_s1 = (l_dim <= 4U);
    const size_t seedbuf_sz = 2U * SEEDBYTES + CRHBYTES;
    const size_t s1_cnt = use_slot_s1 ? 0U : (size_t)l_dim;
    const size_t ws_bytes = (3U + s1_cnt) * sizeof(poly) + seedbuf_sz;
    uint8_t *raw = (uint8_t *)malloc(ws_bytes);
    poly *a_buf, *t_buf, *s2_buf, *s1_hat;
    uint8_t *seedbuf;
    const uint8_t *rho, *rhoprime, *key;
    uint8_t *sk_s1, *sk_s2, *sk_t0;
    uint32_t k, l;
    int op_active = 0;
    int rc = -1;

    if (raw == NULL) {
        return -1;
    }

    a_buf = (poly *)(void *)raw;
    t_buf = a_buf + 1;
    s2_buf = t_buf + 1;
    s1_hat = s2_buf + 1;
    seedbuf = (uint8_t *)(s1_hat + s1_cnt);

    memcpy(seedbuf, seed, SEEDBYTES);
    seedbuf[SEEDBYTES + 0] = (uint8_t)k_dim;
    seedbuf[SEEDBYTES + 1] = (uint8_t)l_dim;
    MLDSA_OP_CHECK(OP_hash(OP_ALG_SHAKE256, seedbuf, (int)seedbuf_sz, seedbuf, SEEDBYTES + 2));
    rho = seedbuf;
    rhoprime = rho + SEEDBYTES;
    key = rhoprime + CRHBYTES;

    memcpy(pk, rho, SEEDBYTES);
    memcpy(sk, rho, SEEDBYTES);
    memcpy(sk + SEEDBYTES, key, SEEDBYTES);
    sk_s1 = sk + 2 * SEEDBYTES + TRBYTES;
    sk_s2 = sk_s1 + l_dim * eta_bytes;
    sk_t0 = sk_s2 + k_dim * eta_bytes;

    /* Sample s1[0..L-1], pack directly into sk_s1, and transform to NTT with overlap.
     * For ML-DSA-44 (L=4), s1_hat[0..3] stays resident in NTT slots 4..7. */
    for (l = 0; l < l_dim; ++l) {
        uint32_t slot = use_slot_s1 ? (4U + l) : 0U;

        MLDSA_OP_CHECK(poly_uniform_eta_buf(t_buf, (uint8_t *)a_buf->coeffs, rhoprime, (uint16_t)l));
        f_polyeta_pack(sk_s1 + l * eta_bytes, t_buf);
        poly_caddq(t_buf);

        if (l > 0U) {
            MLDSA_NTT_WAIT();
            if (!use_slot_s1) {
                MLDSA_OP_CHECK(OP_ntt_store(s1_hat[l - 1U].coeffs, 0U));
            }
        }
        MLDSA_OP_CHECK(OP_ntt_load(slot, t_buf->coeffs));
        MLDSA_NTT_START(OP_NTT_FWD, slot, 0U, slot);
    }

    /* Overlap sampling A[0][0] with the final NTT(s1[L-1]). */
    MLDSA_OP_CHECK(poly_uniform_buf(a_buf, (uint8_t *)t_buf->coeffs, rho, 0U));
    MLDSA_NTT_WAIT();
    if (!use_slot_s1) {
        MLDSA_OP_CHECK(OP_ntt_store(s1_hat[l_dim - 1U].coeffs, 0U));
    }

    /* Fused row-by-row t[k] = INTT(sum_l A[k][l] * s1_hat[l]) + s2[k],
     * immediately power2round + pack into pk and sk_t0. */
    for (k = 0; k < k_dim; ++k) {
        for (l = 0; l < l_dim; ++l) {
            uint32_t opb_slot = use_slot_s1 ? (4U + l) : 1U;
            uint32_t prod_slot = (l == 0U) ? 2U : 3U;

            MLDSA_OP_CHECK(OP_ntt_load(0U, a_buf->coeffs));
            if (!use_slot_s1) {
                MLDSA_OP_CHECK(OP_ntt_load(1U, s1_hat[l].coeffs));
            }
            MLDSA_NTT_START(OP_NTT_PWM8, 0U, opb_slot, prod_slot);

            if (l + 1U < l_dim) {
                MLDSA_OP_CHECK(poly_uniform_buf(a_buf, (uint8_t *)t_buf->coeffs, rho, (uint16_t)((k << 8) + (l + 1U))));
            } else {
                MLDSA_OP_CHECK(poly_uniform_eta_buf(s2_buf, (uint8_t *)t_buf->coeffs, rhoprime, (uint16_t)(l_dim + k)));
                f_polyeta_pack(sk_s2 + k * eta_bytes, s2_buf);
            }

            MLDSA_NTT_WAIT();
            if (l > 0U) {
                MLDSA_OP_CHECK(OP_ntt_op(OP_NTT_ADD, 3U, 2U, 2U, 0));
            }
        }

        MLDSA_OP_CHECK(OP_ntt_store(t_buf->coeffs, 2U));
        poly_freeze(t_buf);
        MLDSA_OP_CHECK(OP_ntt_load(2U, t_buf->coeffs));
        MLDSA_NTT_START(OP_NTT_INV, 2U, 0U, 2U);

        if (k + 1U < k_dim) {
            MLDSA_OP_CHECK(poly_uniform_buf(a_buf, (uint8_t *)t_buf->coeffs, rho, (uint16_t)((k + 1U) << 8)));
        }

        MLDSA_NTT_WAIT();
        MLDSA_OP_CHECK(OP_ntt_store(t_buf->coeffs, 2U));
        poly_caddq_power2round_pack(
            pk + SEEDBYTES + k * POLYT1_PACKEDBYTES,
            sk_t0 + k * POLYT0_PACKEDBYTES,
            t_buf,
            s2_buf);
    }

    MLDSA_OP_CHECK(OP_hash(OP_ALG_SHAKE256, sk + 2 * SEEDBYTES, TRBYTES, pk, CRYPTO_PUBLICKEYBYTES));
    rc = 0;

fail:
    if (op_active) {
        (void)OP_ntt_wait();
    }
    mldsa_zeroize(raw, ws_bytes);
    free(raw);
    OP_ntt_clear(0U);
    return rc;
}

int MLDSA_crypto_sign_keypair(mldsa_level_t level, uint8_t *pk, uint8_t *sk) {
    uint8_t seed[SEEDBYTES];
    int rc;

    if (!mldsa_level_valid(level) || pk == NULL || sk == NULL) {
        return -1;
    }
    if (OP_trng(seed, SEEDBYTES) != OP_SUCCESS) {
        mldsa_zeroize(seed, sizeof(seed));
        return -1;
    }
    rc = MLDSA_crypto_sign_keypair_seed(level, pk, sk, seed);
    mldsa_zeroize(seed, sizeof(seed));
    return rc;
}

#if ENABLE_PERFORM_TEST
int32_t rej_time = 0;
#endif

int MLDSA_crypto_sign_signature_ctx(mldsa_level_t level,
        uint8_t *sig, size_t *siglen,
        const uint8_t *m, size_t mlen,
        const uint8_t *ctx, size_t ctxlen,
        const uint8_t *sk) {
    if (siglen != NULL) {
        *siglen = 0;
    }
    if (!mldsa_level_valid(level) || sig == NULL || siglen == NULL || sk == NULL ||
        (m == NULL && mlen != 0) || (ctx == NULL && ctxlen != 0) || ctxlen > 255) {
        return -1;
    }
#if ENABLE_PERFORM_TEST
    rej_time = 0;
#endif
    g_curr_level = level;

    const uint32_t k_dim = K;
    const uint32_t l_dim = L;
    const uint32_t eta_bytes = POLYETA_PACKEDBYTES;
    const uint32_t w1_bytes = POLYW1_PACKEDBYTES;
    const int use_slot_y = (l_dim <= 4U);
#if MLDSA_CACHE_A_IN_SIGN
    const int cache_a = ((k_dim * l_dim) <= MLDSA_A_CACHE_MAX_POLYS);
#else
    const int cache_a = 0;
#endif
    const size_t y_hat_cnt = use_slot_y ? 0U : (size_t)l_dim;
    const size_t a_cnt = cache_a ? (size_t)(k_dim * l_dim) : 0U;
    const size_t state_sz = ALIGN_UP_8(sizeof(shake256incctx));
    const size_t poly_sz = (2U + (size_t)l_dim + (size_t)k_dim + y_hat_cnt) * sizeof(poly);
    const size_t packed_sz = ((size_t)l_dim + a_cnt) * POLY24_WORDS * sizeof(uint32_t);
    const size_t w1_sz = (size_t)k_dim * N;
    const size_t seedbuf_sz = 2U * SEEDBYTES + TRBYTES + RNDBYTES + 2U * CRHBYTES;
    const size_t hint_bits_sz = (size_t)k_dim * (N / 8U);
    const size_t ws_bytes = state_sz + poly_sz + packed_sz + w1_sz + seedbuf_sz + hint_bits_sz;
    uint8_t *raw = (uint8_t *)malloc(ws_bytes);
    shake256incctx *state;
    poly *tmp0, *tmp1, *y, *w0, *y_hat;
    uint32_t *s1_hat, *a_hat;
    uint8_t *w1_compact, *seedbuf, *hint_bits;
    uint8_t *rho, *tr, *key, *rnd, *mu, *rhoprime;
    const uint8_t *sk_s1 = sk + 2 * SEEDBYTES + TRBYTES;
    const uint8_t *sk_s2 = sk_s1 + l_dim * eta_bytes;
    const uint8_t *sk_t0 = sk_s2 + k_dim * eta_bytes;
    uint16_t nonce = 0;
    int a_cached = 0;
    int op_active = 0;
    int rc = -1;
    uint32_t k, l, i;

    if (raw == NULL) {
        return -1;
    }

    state = (shake256incctx *)(void *)raw;
    tmp0 = (poly *)(void *)(raw + state_sz);
    tmp1 = tmp0 + 1;
    y = tmp1 + 1;
    w0 = y + l_dim;
    y_hat = w0 + k_dim;
    s1_hat = (uint32_t *)(void *)(raw + state_sz + poly_sz);
    a_hat = s1_hat + (size_t)l_dim * POLY24_WORDS;
    w1_compact = raw + state_sz + poly_sz + packed_sz;
    seedbuf = w1_compact + w1_sz;
    hint_bits = seedbuf + seedbuf_sz;

    rho = seedbuf;
    tr = rho + SEEDBYTES;
    key = tr + TRBYTES;
    rnd = key + SEEDBYTES;
    mu = rnd + RNDBYTES;
    rhoprime = mu + CRHBYTES;

    memcpy(rho, sk, SEEDBYTES);
    memcpy(key, sk + SEEDBYTES, SEEDBYTES);
    memcpy(tr, sk + 2 * SEEDBYTES, TRBYTES);

    /* Compute mu = CRH(tr, 0, ctxlen, ctx, msg) */
    mu[0] = 0;
    mu[1] = (uint8_t)ctxlen;
    MLDSA_OP_CHECK(OP_hash_init(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3));
    MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, tr, TRBYTES));
    MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, mu, 2));
    if (ctxlen != 0) {
        MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, ctx, (int)ctxlen));
    }
    if (mlen != 0) {
        MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, m, (int)mlen));
    }
    MLDSA_OP_CHECK(OP_hash_squeeze(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, mu, CRHBYTES));

    if (OP_trng(rnd, RNDBYTES) != OP_SUCCESS) {
        goto fail;
    }
    MLDSA_OP_CHECK(OP_hash(OP_ALG_SHAKE256, rhoprime, CRHBYTES, key, SEEDBYTES + RNDBYTES + CRHBYTES));

    /* Precompute NTT(s1[0..L-1]) into 24-bit packed s1_hat[] with async overlap. */
    for (l = 0; l < l_dim; ++l) {
        f_polyeta_unpack(tmp0, sk_s1 + l * eta_bytes);
        poly_caddq(tmp0);
        if (l > 0U) {
            MLDSA_NTT_WAIT();
            MLDSA_OP_CHECK(OP_ntt_store(tmp1->coeffs, 0U));
        }
        MLDSA_OP_CHECK(OP_ntt_load(0U, tmp0->coeffs));
        MLDSA_NTT_START(OP_NTT_FWD, 0U, 0U, 0U);
        if (l > 0U) {
            poly_pack24(s1_hat + (size_t)(l - 1U) * POLY24_WORDS, tmp1);
        }
    }
    MLDSA_NTT_WAIT();
    MLDSA_OP_CHECK(OP_ntt_store(tmp1->coeffs, 0U));
    poly_pack24(s1_hat + (size_t)(l_dim - 1U) * POLY24_WORDS, tmp1);

rej:
    if ((uint32_t)nonce * l_dim + l_dim > 65536U) {
        goto fail;
    }
#if ENABLE_PERFORM_TEST
    rej_time++;
#endif
    /* Sample y[0..L-1] and compute NTT(y) directly in NTT slots 4..7 when L<=4. */
    for (l = 0; l < l_dim; ++l) {
        uint32_t slot = use_slot_y ? (4U + l) : 0U;

        MLDSA_OP_CHECK(poly_uniform_gamma1_buf(&y[l], (uint8_t *)tmp0->coeffs, rhoprime, (uint16_t)(l_dim * nonce + l)));
        poly_copy_caddq(tmp0, &y[l]);

        if (l > 0U) {
            MLDSA_NTT_WAIT();
            if (!use_slot_y) {
                MLDSA_OP_CHECK(OP_ntt_store(y_hat[l - 1U].coeffs, 0U));
            }
        }
        MLDSA_OP_CHECK(OP_ntt_load(slot, tmp0->coeffs));
        MLDSA_NTT_START(OP_NTT_FWD, slot, 0U, slot);
    }
    nonce++;

    /* Overlap preparing A[0][0] (sample on pass 1, unpack24 on retry) with final NTT(y[L-1]). */
    if (!a_cached) {
        MLDSA_OP_CHECK(poly_uniform_buf(tmp1, (uint8_t *)tmp0->coeffs, rho, 0U));
    } else {
        poly_unpack24(tmp0, a_hat);
    }
    MLDSA_NTT_WAIT();
    if (!use_slot_y) {
        MLDSA_OP_CHECK(OP_ntt_store(y_hat[l_dim - 1U].coeffs, 0U));
    }

    /* Compute w = A * y and decompose into (w1, w0) in a single fused pass per row. */
    for (k = 0; k < k_dim; ++k) {
        for (l = 0; l < l_dim; ++l) {
            uint32_t opb_slot = use_slot_y ? (4U + l) : 1U;
            uint32_t prod_slot = (l == 0U) ? 2U : 3U;
            const poly *a_cur = a_cached ? tmp0 : tmp1;

            MLDSA_OP_CHECK(OP_ntt_load(0U, a_cur->coeffs));
            if (!use_slot_y) {
                MLDSA_OP_CHECK(OP_ntt_load(1U, y_hat[l].coeffs));
            }
            MLDSA_NTT_START(OP_NTT_PWM8, 0U, opb_slot, prod_slot);

            if (!a_cached) {
                if (cache_a) {
                    poly_pack24(a_hat + (size_t)(k * l_dim + l) * POLY24_WORDS, tmp1);
                }
                if (l + 1U < l_dim) {
                    MLDSA_OP_CHECK(poly_uniform_buf(tmp1, (uint8_t *)tmp0->coeffs, rho, (uint16_t)((k << 8) + (l + 1U))));
                }
            } else if (l + 1U < l_dim) {
                poly_unpack24(tmp0, a_hat + (size_t)(k * l_dim + l + 1U) * POLY24_WORDS);
            }

            MLDSA_NTT_WAIT();
            if (l > 0U) {
                MLDSA_OP_CHECK(OP_ntt_op(OP_NTT_ADD, 3U, 2U, 2U, 0));
            }
        }

        MLDSA_OP_CHECK(OP_ntt_store(tmp0->coeffs, 2U));
        poly_freeze(tmp0);
        MLDSA_OP_CHECK(OP_ntt_load(2U, tmp0->coeffs));
        MLDSA_NTT_START(OP_NTT_INV, 2U, 0U, 2U);

        if (!a_cached) {
            if (k + 1U < k_dim) {
                MLDSA_OP_CHECK(poly_uniform_buf(tmp1, (uint8_t *)tmp0->coeffs, rho, (uint16_t)((k + 1U) << 8)));
            }
            MLDSA_NTT_WAIT();
            MLDSA_OP_CHECK(OP_ntt_store(tmp0->coeffs, 2U));
            poly_caddq_decompose_pack_w1(
                &sig[k * w1_bytes],
                &w1_compact[k * N],
                &w0[k],
                tmp0);
        } else {
            if (k > 0U) {
                poly_caddq_decompose_pack_w1(
                    &sig[(k - 1U) * w1_bytes],
                    &w1_compact[(k - 1U) * N],
                    &w0[k - 1U],
                    tmp1);
            }
            if (k + 1U < k_dim) {
                poly_unpack24(tmp0, a_hat + (size_t)(k + 1U) * l_dim * POLY24_WORDS);
            }
            MLDSA_NTT_WAIT();
            MLDSA_OP_CHECK(OP_ntt_store(tmp1->coeffs, 2U));
        }
    }
    if (a_cached) {
        poly_caddq_decompose_pack_w1(
            &sig[(k_dim - 1U) * w1_bytes],
            &w1_compact[(k_dim - 1U) * N],
            &w0[k_dim - 1U],
            tmp1);
    } else if (cache_a) {
        a_cached = 1;
    }

    /* Commitment hash c_tilde = H(mu || w1_packed) and challenge polynomial cp -> slot 3. */
    MLDSA_OP_CHECK(OP_hash_init(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3));
    MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, mu, CRHBYTES));
    MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, sig, (int)(k_dim * w1_bytes)));
    MLDSA_OP_CHECK(OP_hash_squeeze(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, sig, CTILDEBYTES));

    MLDSA_OP_CHECK(poly_challenge_buf(tmp0, (uint8_t *)tmp1->coeffs, state, sig));
    poly_caddq(tmp0);
    MLDSA_OP_CHECK(OP_ntt_load(3U, tmp0->coeffs));
    MLDSA_NTT_START(OP_NTT_FWD, 3U, 0U, 3U);
    poly_unpack24(tmp1, s1_hat);
    MLDSA_NTT_WAIT();

    uint32_t reject = 0;
    /* Compute z = y + c*s1 in place inside y[] and check ||z||_inf < GAMMA1 - BETA.
     * cp_hat remains resident in slot 3. */
    for (l = 0; l < l_dim; ++l) {
        MLDSA_OP_CHECK(OP_ntt_load(1U, tmp1->coeffs));
        MLDSA_NTT_START(OP_NTT_PWM8, 3U, 1U, 2U);
        if (l + 1U < l_dim) {
            poly_unpack24(tmp1, s1_hat + (size_t)(l + 1U) * POLY24_WORDS);
        }
        MLDSA_NTT_WAIT();
        MLDSA_OP_CHECK(OP_ntt_op(OP_NTT_INV, 2U, 0U, 2U, 0));
        MLDSA_OP_CHECK(OP_ntt_store(tmp0->coeffs, 2U));

        reject |= (uint32_t)poly_add_reduce_chknorm(&y[l], tmp0, &y[l], GAMMA1 - BETA);
    }

    /* Full-attempt CT: check w0 - c*s2, bound c*t0, and record hints at fixed addresses. */
    {
        uint8_t *hint = sig + CTILDEBYTES + l_dim * POLYZ_PACKEDBYTES;
        uint32_t n = 0;

        for (i = 0; i < k_dim; ++i) {
            int w0_bad;

            f_polyeta_unpack(tmp0, sk_s2 + i * eta_bytes);
            poly_caddq(tmp0);
            MLDSA_OP_CHECK(OP_ntt_load(1U, tmp0->coeffs));
            MLDSA_NTT_START(OP_NTT_FWD, 1U, 0U, 1U);

            /* Overlap unpacking t0[i] + caddq with NTT(s2[i]). */
            polyt0_unpack(tmp1, sk_t0 + i * POLYT0_PACKEDBYTES);
            poly_caddq(tmp1);

            MLDSA_NTT_WAIT();
            MLDSA_OP_CHECK(OP_ntt_op(OP_NTT_PWM8, 3U, 1U, 0U, 0));
            MLDSA_OP_CHECK(OP_ntt_op(OP_NTT_INV, 0U, 0U, 0U, 0));
            MLDSA_OP_CHECK(OP_ntt_store(tmp0->coeffs, 0U));

            /* Launch NTT(t0[i]) and overlap with fused w0 - cs2 + chknorm. */
            MLDSA_OP_CHECK(OP_ntt_load(2U, tmp1->coeffs));
            MLDSA_NTT_START(OP_NTT_FWD, 2U, 0U, 2U);

            w0_bad = poly_sub_reduce_chknorm(&w0[i], &w0[i], tmp0, GAMMA2 - BETA);
            MLDSA_NTT_WAIT();
            reject |= (uint32_t)w0_bad;

            /* t0_hat[i] is already in slot 2. Compute c*t0[i]. */
            MLDSA_OP_CHECK(OP_ntt_op(OP_NTT_PWM8, 3U, 2U, 2U, 0));
            MLDSA_OP_CHECK(OP_ntt_op(OP_NTT_INV, 2U, 0U, 2U, 0));
            MLDSA_OP_CHECK(OP_ntt_store(tmp0->coeffs, 2U));

            reject |= (uint32_t)poly_reduce_chknorm(tmp0, GAMMA2);

            n = poly_add_make_hint_bits(hint_bits + (size_t)i * (N / 8U), n,
                                        &w0[i], tmp0, &w1_compact[i * N]);
        }
        reject |= (uint32_t)(n > OMEGA);
        if (reject)
            goto rej;

        /* Candidate accepted: pack public hint indices from fixed bitmap. */
        memset(hint, 0, OMEGA + k_dim);
        {
            uint32_t pos = 0;
            for (i = 0; i < k_dim; ++i) {
                const uint8_t *hb = hint_bits + (size_t)i * (N / 8U);
                for (unsigned int byte_idx = 0; byte_idx < N / 8U; ++byte_idx) {
                    uint32_t mask = hb[byte_idx];
                    if (mask != 0U) {
                        unsigned int base = byte_idx << 3;
                        for (unsigned int b = 0; b < 8U; ++b) {
                            if (mask & (1U << b)) {
                                hint[pos++] = (uint8_t)(base + b);
                            }
                        }
                    }
                }
                hint[OMEGA + i] = (uint8_t)pos;
            }
        }
    }

    /* Pack signature z (stored in place inside y[]). */
    for (l = 0; l < l_dim; ++l) {
        f_polyz_pack(sig + CTILDEBYTES + l * POLYZ_PACKEDBYTES, &y[l]);
    }
    *siglen = CRYPTO_BYTES;
    rc = 0;

fail:
    if (op_active) {
        (void)OP_ntt_wait();
    }
    if (rc != 0) {
        *siglen = 0;
    }
    mldsa_zeroize(state, state_sz + poly_sz + (size_t)l_dim * POLY24_WORDS * sizeof(uint32_t));
    mldsa_zeroize(seedbuf, seedbuf_sz + hint_bits_sz);
    free(raw);
    OP_ntt_clear(0U);
    return rc;
}

int MLDSA_crypto_sign_verify_ctx(mldsa_level_t level,
        const uint8_t *sig, size_t siglen,
        const uint8_t *m, size_t mlen,
        const uint8_t *ctx, size_t ctxlen,
        const uint8_t *pk) {
    if (!mldsa_level_valid(level) || sig == NULL || pk == NULL ||
        (m == NULL && mlen != 0) || (ctx == NULL && ctxlen != 0) || ctxlen > 255) {
        return -1;
    }
    g_curr_level = level;

    if (siglen != CRYPTO_BYTES) {
        return -1;
    }

    const uint32_t k_dim = K;
    const uint32_t l_dim = L;
    const uint32_t w1_bytes = POLYW1_PACKEDBYTES;
    const uint32_t ctilde_bytes = CTILDEBYTES;
    const int use_slot_z = (l_dim <= 4U);
    const size_t state_sz = ALIGN_UP_8(sizeof(shake256incctx));
    const size_t poly_sz = ((size_t)l_dim + (size_t)k_dim + 2U) * sizeof(poly);
    const size_t w1_sz = (size_t)k_dim * w1_bytes;
    const size_t ws_bytes = state_sz + poly_sz + w1_sz + SEEDBYTES + CRHBYTES + 64U + 64U;
    uint8_t *raw = (uint8_t *)malloc(ws_bytes);
    shake256incctx *state;
    poly *z, *h, *tmp0, *tmp1;
    uint8_t *w1_buf, *rho, *mu, *c, *c2;
    polyvecl z_vec;
    polyveck h_vec;
    uint32_t k, l, i;
    uint8_t diff = 0;
    int op_active = 0;
    int rc = -1;

    if (raw == NULL) {
        return -1;
    }

    state = (shake256incctx *)(void *)raw;
    z = (poly *)(void *)(raw + state_sz);
    h = z + l_dim;
    tmp0 = h + k_dim;
    tmp1 = tmp0 + 1;
    w1_buf = raw + state_sz + poly_sz;
    rho = w1_buf + w1_sz;
    mu = rho + SEEDBYTES;
    c = mu + CRHBYTES;
    c2 = c + 64U;

    z_vec.vec = z;
    h_vec.vec = h;

    memcpy(rho, pk, SEEDBYTES);
    if (unpack_sig(c, &z_vec, &h_vec, sig)) {
        goto cleanup;
    }
    if (polyvecl_chknorm(&z_vec, GAMMA1 - BETA)) {
        goto cleanup;
    }

    /* Compute mu = CRH(H(pk), 0, ctxlen, ctx, msg) */
    MLDSA_OP_CHECK(OP_hash(OP_ALG_SHAKE256, mu, TRBYTES, pk, CRYPTO_PUBLICKEYBYTES));
    MLDSA_OP_CHECK(OP_hash_init(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3));
    MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, mu, TRBYTES));
    mu[0] = 0;
    mu[1] = (uint8_t)ctxlen;
    MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, mu, 2));
    if (ctxlen != 0) {
        MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, ctx, (int)ctxlen));
    }
    if (mlen != 0) {
        MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, m, (int)mlen));
    }
    MLDSA_OP_CHECK(OP_hash_squeeze(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, mu, CRHBYTES));

    /* Transform cp -> slot 3 (resident for all K rows across all levels). */
    MLDSA_OP_CHECK(poly_challenge_buf(tmp0, (uint8_t *)tmp1->coeffs, state, c));
    poly_caddq(tmp0);
    MLDSA_OP_CHECK(OP_ntt_load(3U, tmp0->coeffs));
    MLDSA_NTT_START(OP_NTT_FWD, 3U, 0U, 3U);

    poly_caddq(&z[0]);
    MLDSA_NTT_WAIT();

    /* Transform z[0..L-1] -> slots 4..7 when L<=4. */
    for (l = 0; l < l_dim; ++l) {
        uint32_t slot = use_slot_z ? (4U + l) : 0U;

        MLDSA_OP_CHECK(OP_ntt_load(slot, z[l].coeffs));
        MLDSA_NTT_START(OP_NTT_FWD, slot, 0U, slot);

        if (l + 1U < l_dim) {
            poly_caddq(&z[l + 1U]);
        } else {
            MLDSA_OP_CHECK(poly_uniform_buf(tmp0, (uint8_t *)tmp1->coeffs, rho, 0U));
        }
        MLDSA_NTT_WAIT();
        if (!use_slot_z) {
            MLDSA_OP_CHECK(OP_ntt_store(z[l].coeffs, 0U));
        }
    }

    pk += SEEDBYTES;
    for (k = 0; k < k_dim; ++k) {
        for (l = 0; l < l_dim; ++l) {
            uint32_t opb_slot = use_slot_z ? (4U + l) : 1U;
            uint32_t prod_slot = (l == 0U) ? 2U : (use_slot_z ? 1U : 4U);

            MLDSA_OP_CHECK(OP_ntt_load(0U, tmp0->coeffs));
            if (!use_slot_z) {
                MLDSA_OP_CHECK(OP_ntt_load(1U, z[l].coeffs));
            }
            MLDSA_NTT_START(OP_NTT_PWM8, 0U, opb_slot, prod_slot);

            if (l + 1U < l_dim) {
                MLDSA_OP_CHECK(poly_uniform_buf(tmp0, (uint8_t *)tmp1->coeffs, rho, (uint16_t)((k << 8) + (l + 1U))));
            } else {
                polyt1_unpack(tmp1, pk + k * POLYT1_PACKEDBYTES);
                poly_shiftl(tmp1);
            }

            MLDSA_NTT_WAIT();
            if (l > 0U) {
                MLDSA_OP_CHECK(OP_ntt_op(OP_NTT_ADD, prod_slot, 2U, 2U, 0));
            }
        }

        /* Compute c * t1[k] * 2^D in slot 0. */
        MLDSA_OP_CHECK(OP_ntt_load(0U, tmp1->coeffs));
        MLDSA_OP_CHECK(OP_ntt_op(OP_NTT_FWD, 0U, 0U, 0U, 0));
        MLDSA_OP_CHECK(OP_ntt_op(OP_NTT_PWM8, 0U, 3U, 0U, 0));

        /* Fused freeze(Az - c*t1*2^D) -> [0, Q-1], then INTT. */
        MLDSA_OP_CHECK(OP_ntt_store(tmp0->coeffs, 2U));
        MLDSA_OP_CHECK(OP_ntt_store(tmp1->coeffs, 0U));
        poly_sub_freeze(tmp0, tmp0, tmp1);
        MLDSA_OP_CHECK(OP_ntt_load(2U, tmp0->coeffs));
        MLDSA_NTT_START(OP_NTT_INV, 2U, 0U, 2U);

        if (k + 1U < k_dim) {
            MLDSA_OP_CHECK(poly_uniform_buf(tmp0, (uint8_t *)tmp1->coeffs, rho, (uint16_t)((k + 1U) << 8)));
        }

        MLDSA_NTT_WAIT();
        MLDSA_OP_CHECK(OP_ntt_store(tmp1->coeffs, 2U));

        poly_caddq_use_hint_pack_w1(&w1_buf[k * w1_bytes], tmp1, &h[k]);
    }

    MLDSA_OP_CHECK(OP_hash_init(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3));
    MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, mu, CRHBYTES));
    MLDSA_OP_CHECK(OP_hash_absorb(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, w1_buf, (int)(k_dim * w1_bytes)));
    MLDSA_OP_CHECK(OP_hash_squeeze(OP_ALG_SHAKE256, state->ctx, OP_STATE_SIZE_SHA3, c2, (int)ctilde_bytes));

    for (i = 0; i < ctilde_bytes; ++i) {
        diff |= (uint8_t)(c[i] ^ c2[i]);
    }
    rc = (diff == 0U) ? 0 : -1;

fail:
cleanup:
    if (op_active) {
        (void)OP_ntt_wait();
    }
    free(raw);
    return rc;
}

int MLDSA_crypto_sign_ctx(mldsa_level_t level,
        uint8_t *sm, size_t *smlen,
        const uint8_t *m, size_t mlen,
        const uint8_t *ctx, size_t ctxlen,
        const uint8_t *sk) {
    int ret;
    size_t i;

    if (smlen != NULL) {
        *smlen = 0;
    }
    if (!mldsa_level_valid(level) || sm == NULL || smlen == NULL || sk == NULL ||
        (m == NULL && mlen != 0) || (ctx == NULL && ctxlen != 0) || ctxlen > 255) {
        return -1;
    }
    g_curr_level = level;
    if (mlen > SIZE_MAX - CRYPTO_BYTES) {
        return -1;
    }

    for (i = 0; i < mlen; ++i) {
        sm[CRYPTO_BYTES + mlen - 1 - i] = m[mlen - 1 - i];
    }
    ret = MLDSA_crypto_sign_signature_ctx(level, sm, smlen, sm + CRYPTO_BYTES, mlen, ctx, ctxlen, sk);
    if (ret == 0) {
        *smlen += mlen;
    } else {
        *smlen = 0;
    }
    return ret;
}

int MLDSA_crypto_sign_open_ctx(mldsa_level_t level,
        uint8_t *m, size_t *mlen,
        const uint8_t *sm, size_t smlen,
        const uint8_t *ctx, size_t ctxlen,
        const uint8_t *pk) {
    size_t i;

    if (!mldsa_level_valid(level) || mlen == NULL || sm == NULL || pk == NULL) {
        if (mlen != NULL) {
            *mlen = 0;
        }
        return -1;
    }
    g_curr_level = level;
    if (smlen < CRYPTO_BYTES) {
        goto badsig;
    }

    *mlen = smlen - CRYPTO_BYTES;
    if (MLDSA_crypto_sign_verify_ctx(level, sm, CRYPTO_BYTES,
            sm + CRYPTO_BYTES, *mlen, ctx, ctxlen, pk)) {
        goto badsig;
    } else {
        for (i = 0; i < *mlen; ++i) {
            m[i] = sm[CRYPTO_BYTES + i];
        }
        return 0;
    }

badsig:
    *mlen = 0;
    for (i = 0; i < smlen; ++i) {
        m[i] = 0;
    }

    return -1;
}

int MLDSA_crypto_sign_signature(mldsa_level_t level,
        uint8_t *sig, size_t *siglen,
        const uint8_t *m, size_t mlen,
        const uint8_t *sk) {
    return MLDSA_crypto_sign_signature_ctx(level, sig, siglen, m, mlen, NULL, 0, sk);
}

int MLDSA_crypto_sign(mldsa_level_t level,
        uint8_t *sm, size_t *smlen,
        const uint8_t *m, size_t mlen,
        const uint8_t *sk) {
    return MLDSA_crypto_sign_ctx(level, sm, smlen, m, mlen, NULL, 0, sk);
}

int MLDSA_crypto_sign_verify(mldsa_level_t level,
        const uint8_t *sig, size_t siglen,
        const uint8_t *m, size_t mlen,
        const uint8_t *pk) {
    return MLDSA_crypto_sign_verify_ctx(level, sig, siglen, m, mlen, NULL, 0, pk);
}

int MLDSA_crypto_sign_open(mldsa_level_t level,
        uint8_t *m, size_t *mlen,
        const uint8_t *sm, size_t smlen,
        const uint8_t *pk) {
    return MLDSA_crypto_sign_open_ctx(level, m, mlen, sm, smlen, NULL, 0, pk);
}

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "params.h"
#include "poly.h"
#include "mldsa44_poly.h"
#include "mldsa65_poly.h"
#include "mldsa87_poly.h"
#include "reduce.h"
#include "rounding.h"
#include "symmetric.h"
#include "operator_interface.h"

struct PolyFunctions const* polyfuncs[] = {
#if ENABLE_MLDSA_44
    &mldsa44_poly_funcs,
#endif
#if ENABLE_MLDSA_65
    &mldsa65_poly_funcs,
#endif
#if ENABLE_MLDSA_87
    &mldsa87_poly_funcs
#endif
};

/* Non-elided constant-time buffer zeroization (word-wise when aligned). */
void mldsa_zeroize(void *ptr, size_t len) {
    volatile uint8_t *p = (volatile uint8_t *)ptr;
    if (ptr == NULL || len == 0) {
        return;
    }
    while (len > 0 && (((uintptr_t)p & 3U) != 0U)) {
        *p++ = 0;
        --len;
    }
    volatile uint32_t *w = (volatile uint32_t *)(void *)p;
    while (len >= 16U) {
        w[0] = 0;
        w[1] = 0;
        w[2] = 0;
        w[3] = 0;
        w += 4;
        len -= 16U;
    }
    while (len >= 4U) {
        *w++ = 0;
        len -= 4U;
    }
    p = (volatile uint8_t *)w;
    while (len > 0) {
        *p++ = 0;
        --len;
    }
#if defined(__GNUC__) || defined(__clang__)
    __asm__ volatile("" :: "r"(ptr) : "memory");
#endif
}

static inline uint32_t load32_le_aligned(const uint8_t *p) {
    uint32_t w;
#if defined(__GNUC__) || defined(__clang__)
    memcpy(&w, __builtin_assume_aligned(p, 4), sizeof(w));
#else
    memcpy(&w, p, sizeof(w));
#endif
    return w;
}

void poly_reduce(poly *a) {
    unsigned int i;

    for (i = 0; i < N; ++i) {
        a->coeffs[i] = reduce32(a->coeffs[i]);
    }
}

void poly_caddq(poly *a) {
    unsigned int i;

    for (i = 0; i < N; ++i) {
        a->coeffs[i] = caddq(a->coeffs[i]);
    }
}

void poly_freeze(poly *a) {
    unsigned int i;

    for (i = 0; i < N; ++i) {
        a->coeffs[i] = freeze(a->coeffs[i]);
    }
}

void poly_add(poly *c, const poly *a, const poly *b) {
    unsigned int i;

    for (i = 0; i < N; ++i) {
        c->coeffs[i] = a->coeffs[i] + b->coeffs[i];
    }
}

void poly_sub(poly *c, const poly *a, const poly *b) {
    unsigned int i;

    for (i = 0; i < N; ++i) {
        c->coeffs[i] = a->coeffs[i] - b->coeffs[i];
    }
}

void poly_sub_freeze(poly *out, const poly *a, const poly *b) {
    unsigned int i;

    for (i = 0; i < N; ++i) {
        out->coeffs[i] = freeze(a->coeffs[i] - b->coeffs[i]);
    }
}

void poly_shiftl(poly *a) {
    unsigned int i;

    for (i = 0; i < N; ++i) {
        a->coeffs[i] <<= D;
    }
}

void poly_ntt(poly *in, poly *out) {
    for (unsigned int i = 0; i < N; ++i) {
        in->coeffs[i] = freeze(in->coeffs[i]);
    }
    OP_ntt_load(0U, in->coeffs);
    OP_ntt_op(OP_NTT_FWD, 0U, 0U, 0U, 0);
    OP_ntt_store(out->coeffs, 0U);
}

void poly_invntt_tomont(poly *a) {
    for (unsigned int i = 0; i < N; ++i) {
        a->coeffs[i] = freeze(a->coeffs[i]);
    }
    OP_ntt_load(0U, a->coeffs);
    OP_ntt_op(OP_NTT_INV, 0U, 0U, 0U, 0);
    OP_ntt_store(a->coeffs, 0U);
}

void poly_pointwise_montgomery(poly *c, const poly *a, const poly *b) {
    unsigned int i;

    for (i = 0; i < N; ++i) {
        c->coeffs[i] = montgomery_reduce((int64_t)a->coeffs[i] * b->coeffs[i]);
    }
}

/* Whole-polynomial power2round (identical across ML-DSA-44/65/87, zero indirect calls). */
void poly_power2round(poly *a1, poly *a0, const poly *a) {
    unsigned int i;

    for (i = 0; i < N; ++i) {
        a1->coeffs[i] = mldsa_power2round_inline(&a0->coeffs[i], a->coeffs[i]);
    }
}

/* Whole-polynomial decompose (level-dispatched once per polynomial, zero indirect calls). */
void poly_decompose(poly *a1, poly *a0, const poly *a) {
    unsigned int i;

    if (GAMMA2 == MLDSA_GAMMA2_88) {
        for (i = 0; i < N; ++i) {
            a1->coeffs[i] = mldsa_decompose_88_inline(&a0->coeffs[i], a->coeffs[i]);
        }
    } else {
        for (i = 0; i < N; ++i) {
            a1->coeffs[i] = mldsa_decompose_32_inline(&a0->coeffs[i], a->coeffs[i]);
        }
    }
}

/* Whole-polynomial branchless constant-time MakeHint. */
unsigned int poly_make_hint(poly *h, const poly *a0, const poly *a1) {
    unsigned int i, s = 0;
    const int32_t gamma2 = GAMMA2;

    for (i = 0; i < N; ++i) {
        uint32_t hb = mldsa_make_hint_ct(a0->coeffs[i], a1->coeffs[i], gamma2);
        h->coeffs[i] = (int32_t)hb;
        s += hb;
    }
    return s;
}

/* Branchless constant-time packed MakeHint: zero indirect calls, zero secret branches. */
unsigned int poly_make_hint_packed(uint8_t *indices, unsigned int offset,
        const poly *a0, const uint8_t a1[N]) {
    unsigned int i;
    uint32_t count = (uint32_t)offset;
    const int32_t gamma2 = GAMMA2;
    const uint32_t omega = (uint32_t)OMEGA;

    for (i = 0; i < N; ++i) {
        uint32_t hb = mldsa_make_hint_ct(a0->coeffs[i], (int32_t)a1[i], gamma2);
        uint32_t lt = (uint32_t)((int32_t)count - (int32_t)omega) >> 31;
        uint32_t safe_idx = count & (0U - lt);
        uint32_t wmask = 0U - (hb & lt);
        uint32_t cur = indices[safe_idx];
        indices[safe_idx] = (uint8_t)((cur & ~wmask) | ((uint32_t)i & wmask));
        count += hb;
    }
    return count;
}

/* Fused (a + b) + branchless constant-time packed MakeHint. */
unsigned int poly_add_make_hint_packed(uint8_t *indices, unsigned int offset,
        const poly *a, const poly *b, const uint8_t a1[N]) {
    unsigned int i;
    uint32_t count = (uint32_t)offset;
    const int32_t gamma2 = GAMMA2;
    const uint32_t omega = (uint32_t)OMEGA;

    for (i = 0; i < N; ++i) {
        int32_t v = a->coeffs[i] + b->coeffs[i];
        uint32_t hb = mldsa_make_hint_ct(v, (int32_t)a1[i], gamma2);
        uint32_t lt = (uint32_t)((int32_t)count - (int32_t)omega) >> 31;
        uint32_t safe_idx = count & (0U - lt);
        uint32_t wmask = 0U - (hb & lt);
        uint32_t cur = indices[safe_idx];
        indices[safe_idx] = (uint8_t)((cur & ~wmask) | ((uint32_t)i & wmask));
        count += hb;
    }
    return count;
}

/* Fused (a + b) + branchless, fixed-address MakeHint into a 256-bit (32-byte) bitmap. */
unsigned int poly_add_make_hint_bits(uint8_t bits[N / 8], unsigned int offset,
        const poly *a, const poly *b, const uint8_t a1[N]) {
    unsigned int byte_idx, bit_idx;
    uint32_t count = (uint32_t)offset;
    const int32_t gamma2 = GAMMA2;

    for (byte_idx = 0; byte_idx < N / 8U; ++byte_idx) {
        unsigned int base = byte_idx << 3;
        uint32_t packed = 0U;
        for (bit_idx = 0; bit_idx < 8U; ++bit_idx) {
            unsigned int i = base + bit_idx;
            int32_t v = a->coeffs[i] + b->coeffs[i];
            uint32_t hb = mldsa_make_hint_ct(v, (int32_t)a1[i], gamma2);
            packed |= hb << bit_idx;
            count += hb;
        }
        bits[byte_idx] = (uint8_t)packed;
    }
    return count;
}

/* Whole-polynomial UseHint (level-dispatched once per polynomial, zero indirect calls). */
void poly_use_hint(poly *b, const poly *a, const poly *h) {
    unsigned int i;

    if (GAMMA2 == MLDSA_GAMMA2_88) {
        for (i = 0; i < N; ++i) {
            b->coeffs[i] = mldsa_use_hint_88_inline(a->coeffs[i], (uint32_t)h->coeffs[i]);
        }
    } else {
        for (i = 0; i < N; ++i) {
            b->coeffs[i] = mldsa_use_hint_32_inline(a->coeffs[i], (uint32_t)h->coeffs[i]);
        }
    }
}

/* KeyGen fused row finalization: freeze(t + s2) -> power2round -> pack(t1, t0). */
void poly_caddq_power2round_pack(uint8_t *pk_t1, uint8_t *sk_t0,
        const poly *t, const poly *s2) {
    unsigned int i;

    for (i = 0; i < N / 8; ++i) {
        int32_t t0[8];
        uint32_t t1[8];
        uint32_t u[8];
        unsigned int j;

        for (j = 0; j < 8; ++j) {
            int32_t v = freeze(t->coeffs[8 * i + j] + s2->coeffs[8 * i + j]);
            t1[j] = (uint32_t)mldsa_power2round_inline(&t0[j], v);
            u[j] = (uint32_t)((1 << (D - 1)) - t0[j]);
        }

        /* Pack 8 x 10-bit t1 into 10 bytes */
        pk_t1[10 * i + 0] = (uint8_t)(t1[0] >> 0);
        pk_t1[10 * i + 1] = (uint8_t)((t1[0] >> 8) | (t1[1] << 2));
        pk_t1[10 * i + 2] = (uint8_t)((t1[1] >> 6) | (t1[2] << 4));
        pk_t1[10 * i + 3] = (uint8_t)((t1[2] >> 4) | (t1[3] << 6));
        pk_t1[10 * i + 4] = (uint8_t)(t1[3] >> 2);
        pk_t1[10 * i + 5] = (uint8_t)(t1[4] >> 0);
        pk_t1[10 * i + 6] = (uint8_t)((t1[4] >> 8) | (t1[5] << 2));
        pk_t1[10 * i + 7] = (uint8_t)((t1[5] >> 6) | (t1[6] << 4));
        pk_t1[10 * i + 8] = (uint8_t)((t1[6] >> 4) | (t1[7] << 6));
        pk_t1[10 * i + 9] = (uint8_t)(t1[7] >> 2);

        /* Pack 8 x 13-bit t0 into 13 bytes */
        sk_t0[13 * i + 0]  = (uint8_t)u[0];
        sk_t0[13 * i + 1]  = (uint8_t)((u[0] >> 8) | (u[1] << 5));
        sk_t0[13 * i + 2]  = (uint8_t)(u[1] >> 3);
        sk_t0[13 * i + 3]  = (uint8_t)((u[1] >> 11) | (u[2] << 2));
        sk_t0[13 * i + 4]  = (uint8_t)((u[2] >> 6) | (u[3] << 7));
        sk_t0[13 * i + 5]  = (uint8_t)(u[3] >> 1);
        sk_t0[13 * i + 6]  = (uint8_t)((u[3] >> 9) | (u[4] << 4));
        sk_t0[13 * i + 7]  = (uint8_t)(u[4] >> 4);
        sk_t0[13 * i + 8]  = (uint8_t)((u[4] >> 12) | (u[5] << 1));
        sk_t0[13 * i + 9]  = (uint8_t)((u[5] >> 7) | (u[6] << 6));
        sk_t0[13 * i + 10] = (uint8_t)(u[6] >> 2);
        sk_t0[13 * i + 11] = (uint8_t)((u[6] >> 10) | (u[7] << 3));
        sk_t0[13 * i + 12] = (uint8_t)(u[7] >> 5);
    }
}

/* Sign fused single-pass DLM: caddq + decompose + w1_pack + w1_compact. */
void poly_caddq_decompose_pack_w1(uint8_t *sig_w1, uint8_t *w1_compact,
        poly *w0, const poly *w) {
    unsigned int i;

    if (GAMMA2 == MLDSA_GAMMA2_88) {
        for (i = 0; i < N / 4; ++i) {
            int32_t c0 = mldsa_decompose_88_inline(&w0->coeffs[4 * i + 0], caddq(w->coeffs[4 * i + 0]));
            int32_t c1 = mldsa_decompose_88_inline(&w0->coeffs[4 * i + 1], caddq(w->coeffs[4 * i + 1]));
            int32_t c2 = mldsa_decompose_88_inline(&w0->coeffs[4 * i + 2], caddq(w->coeffs[4 * i + 2]));
            int32_t c3 = mldsa_decompose_88_inline(&w0->coeffs[4 * i + 3], caddq(w->coeffs[4 * i + 3]));

            w1_compact[4 * i + 0] = (uint8_t)c0;
            w1_compact[4 * i + 1] = (uint8_t)c1;
            w1_compact[4 * i + 2] = (uint8_t)c2;
            w1_compact[4 * i + 3] = (uint8_t)c3;

            sig_w1[3 * i + 0] = (uint8_t)(c0 | (c1 << 6));
            sig_w1[3 * i + 1] = (uint8_t)((c1 >> 2) | (c2 << 4));
            sig_w1[3 * i + 2] = (uint8_t)((c2 >> 4) | (c3 << 2));
        }
    } else {
        for (i = 0; i < N / 2; ++i) {
            int32_t c0 = mldsa_decompose_32_inline(&w0->coeffs[2 * i + 0], caddq(w->coeffs[2 * i + 0]));
            int32_t c1 = mldsa_decompose_32_inline(&w0->coeffs[2 * i + 1], caddq(w->coeffs[2 * i + 1]));

            w1_compact[2 * i + 0] = (uint8_t)c0;
            w1_compact[2 * i + 1] = (uint8_t)c1;

            sig_w1[i] = (uint8_t)(c0 | (c1 << 4));
        }
    }
}

/* Verify fused single-pass DLM: caddq + use_hint + w1_pack. */
void poly_caddq_use_hint_pack_w1(uint8_t *buf_w1, const poly *w, const poly *h) {
    unsigned int i;

    if (GAMMA2 == MLDSA_GAMMA2_88) {
        for (i = 0; i < N / 4; ++i) {
            int32_t c0 = mldsa_use_hint_88_inline(caddq(w->coeffs[4 * i + 0]), (uint32_t)h->coeffs[4 * i + 0]);
            int32_t c1 = mldsa_use_hint_88_inline(caddq(w->coeffs[4 * i + 1]), (uint32_t)h->coeffs[4 * i + 1]);
            int32_t c2 = mldsa_use_hint_88_inline(caddq(w->coeffs[4 * i + 2]), (uint32_t)h->coeffs[4 * i + 2]);
            int32_t c3 = mldsa_use_hint_88_inline(caddq(w->coeffs[4 * i + 3]), (uint32_t)h->coeffs[4 * i + 3]);

            buf_w1[3 * i + 0] = (uint8_t)(c0 | (c1 << 6));
            buf_w1[3 * i + 1] = (uint8_t)((c1 >> 2) | (c2 << 4));
            buf_w1[3 * i + 2] = (uint8_t)((c2 >> 4) | (c3 << 2));
        }
    } else {
        for (i = 0; i < N / 2; ++i) {
            int32_t c0 = mldsa_use_hint_32_inline(caddq(w->coeffs[2 * i + 0]), (uint32_t)h->coeffs[2 * i + 0]);
            int32_t c1 = mldsa_use_hint_32_inline(caddq(w->coeffs[2 * i + 1]), (uint32_t)h->coeffs[2 * i + 1]);

            buf_w1[i] = (uint8_t)(c0 | (c1 << 4));
        }
    }
}

/* Constant-time (branchless) infinity-norm check over all N coefficients:
 * Returns 0 if |a[i]| < B for all i, and 1 otherwise. No secret early exit. */
int poly_chknorm(const poly *a, int32_t B) {
    unsigned int i;
    uint32_t bad = 0;

    if (B > (Q - 1) / 8) {
        return 1;
    }

    for (i = 0; i < N; ++i) {
        int32_t c = a->coeffs[i];
        int32_t t = c >> 31;
        t = c - (t & (2 * c));
        bad |= (uint32_t)(B - 1 - t);
    }
    return (int)(bad >> 31);
}

/* Fused out = reduce32(a + b) + branchless constant-time chknorm. */
int poly_add_reduce_chknorm(poly *out, const poly *a, const poly *b, int32_t bound) {
    unsigned int i;
    uint32_t bad = 0;

    if (bound > (Q - 1) / 8) {
        return 1;
    }
    for (i = 0; i < N; ++i) {
        int32_t v = reduce32(a->coeffs[i] + b->coeffs[i]);
        int32_t t = v >> 31;
        out->coeffs[i] = v;
        t = v - (t & (2 * v));
        bad |= (uint32_t)(bound - 1 - t);
    }
    return (int)(bad >> 31);
}

/* Fused out = reduce32(a - b) + branchless constant-time chknorm. */
int poly_sub_reduce_chknorm(poly *out, const poly *a, const poly *b, int32_t bound) {
    unsigned int i;
    uint32_t bad = 0;

    if (bound > (Q - 1) / 8) {
        return 1;
    }
    for (i = 0; i < N; ++i) {
        int32_t v = reduce32(a->coeffs[i] - b->coeffs[i]);
        int32_t t = v >> 31;
        out->coeffs[i] = v;
        t = v - (t & (2 * v));
        bad |= (uint32_t)(bound - 1 - t);
    }
    return (int)(bad >> 31);
}

/* Fused a = reduce32(a) + branchless constant-time chknorm. */
int poly_reduce_chknorm(poly *a, int32_t bound) {
    unsigned int i;
    uint32_t bad = 0;

    if (bound > (Q - 1) / 8) {
        return 1;
    }
    for (i = 0; i < N; ++i) {
        int32_t v = reduce32(a->coeffs[i]);
        int32_t t = v >> 31;
        a->coeffs[i] = v;
        t = v - (t & (2 * v));
        bad |= (uint32_t)(bound - 1 - t);
    }
    return (int)(bad >> 31);
}

/*************************************************
* Name:        rej_uniform
*
* Description: Sample uniformly random coefficients in [0, Q-1] by
*              performing rejection sampling on array of random bytes.
*              Uses 32-bit word-packed 4-candidate unpacking (12 B = 3 u32)
*              when input is 4-byte aligned.
**************************************************/
static unsigned int rej_uniform(int32_t *a,
                                unsigned int len,
                                const uint8_t *buf,
                                unsigned int buflen) {
    unsigned int ctr = 0, pos = 0;

    if ((((uintptr_t)buf & 3U) == 0U)) {
        while (ctr + 4U <= len && pos + 12U <= buflen) {
            uint32_t w0 = load32_le_aligned(buf + pos);
            uint32_t w1 = load32_le_aligned(buf + pos + 4U);
            uint32_t w2 = load32_le_aligned(buf + pos + 8U);
            pos += 12U;

            uint32_t t0 = w0 & 0x7FFFFFU;
            uint32_t t1 = ((w0 >> 24) | (w1 << 8)) & 0x7FFFFFU;
            uint32_t t2 = ((w1 >> 16) | (w2 << 16)) & 0x7FFFFFU;
            uint32_t t3 = (w2 >> 8) & 0x7FFFFFU;

            if (t0 < Q) a[ctr++] = (int32_t)t0;
            if (t1 < Q) a[ctr++] = (int32_t)t1;
            if (t2 < Q) a[ctr++] = (int32_t)t2;
            if (t3 < Q) a[ctr++] = (int32_t)t3;
        }
    }

    while (ctr < len && pos + 3U <= buflen) {
        uint32_t t = buf[pos++];
        t |= (uint32_t)buf[pos++] << 8;
        t |= (uint32_t)buf[pos++] << 16;
        t &= 0x7FFFFFU;

        if (t < Q) {
            a[ctr++] = (int32_t)t;
        }
    }
    return ctr;
}

#define POLY_UNIFORM_NBLOCKS ((768 + STREAM128_BLOCKBYTES - 1)/STREAM128_BLOCKBYTES)
int poly_uniform_buf(poly *a,
        uint8_t *buf,
        const uint8_t seed[SEEDBYTES],
        uint16_t nonce) {
    unsigned int i, ctr, off;
    unsigned int buflen = POLY_UNIFORM_NBLOCKS * STREAM128_BLOCKBYTES;

    if (OP_xof_start(OP_ALG_SHAKE128, seed, SEEDBYTES, (uint32_t)nonce, 2U) != OP_SUCCESS ||
        OP_xof_squeeze(buf, POLY_UNIFORM_NBLOCKS * STREAM128_BLOCKBYTES, 0) != OP_SUCCESS) {
        return OP_FAILURE;
    }

    ctr = rej_uniform(a->coeffs, N, buf, buflen);

    while (ctr < N) {
        off = buflen % 3U;
        for (i = 0; i < off; ++i) {
            buf[i] = buf[buflen - off + i];
        }

        if (OP_xof_squeeze(buf + off, STREAM128_BLOCKBYTES, 0) != OP_SUCCESS) {
            return OP_FAILURE;
        }
        buflen = STREAM128_BLOCKBYTES + off;
        ctr += rej_uniform(a->coeffs + ctr, N - ctr, buf, buflen);
    }
    return OP_SUCCESS;
}

void poly_uniform(poly *a,
        const uint8_t seed[SEEDBYTES],
        uint16_t nonce) {
    uint32_t buf_words[(POLY_UNIFORM_NBLOCKS * STREAM128_BLOCKBYTES + 4U) / 4U];
    (void)poly_uniform_buf(a, (uint8_t *)buf_words, seed, nonce);
}

#define POLY_UNIFORM_ETA_NBLOCKS ((136 + STREAM256_BLOCKBYTES - 1)/STREAM256_BLOCKBYTES)
int poly_uniform_eta_buf(poly *a,
        uint8_t *buf,
        const uint8_t seed[CRHBYTES],
        uint16_t nonce) {
    unsigned int ctr;
    unsigned int buflen = POLY_UNIFORM_ETA_NBLOCKS * STREAM256_BLOCKBYTES;

    if (OP_xof_start(OP_ALG_SHAKE256, seed, CRHBYTES, (uint32_t)nonce, 2U) != OP_SUCCESS ||
        OP_xof_squeeze(buf, POLY_UNIFORM_ETA_NBLOCKS * STREAM256_BLOCKBYTES, 0) != OP_SUCCESS) {
        mldsa_zeroize(buf, buflen);
        return OP_FAILURE;
    }

    ctr = f_rej_eta(a->coeffs, N, buf, buflen);

    while (ctr < N) {
        if (OP_xof_squeeze(buf, STREAM256_BLOCKBYTES, 0) != OP_SUCCESS) {
            mldsa_zeroize(buf, buflen);
            return OP_FAILURE;
        }
        ctr += f_rej_eta(a->coeffs + ctr, N - ctr, buf, STREAM256_BLOCKBYTES);
    }

    mldsa_zeroize(buf, buflen);
    return OP_SUCCESS;
}

void poly_uniform_eta(poly *a,
        const uint8_t seed[CRHBYTES],
        uint16_t nonce) {
    uint32_t buf_words[(POLY_UNIFORM_ETA_NBLOCKS * STREAM256_BLOCKBYTES) / 4U];
    (void)poly_uniform_eta_buf(a, (uint8_t *)buf_words, seed, nonce);
}

/* POLYZ_PACKEDBYTES is 576 (ML-DSA-44) or 640 (ML-DSA-65/87); both need 5 SHAKE256 blocks (680 B). */
#define POLY_UNIFORM_GAMMA1_MAX_NBLOCKS 5U
int poly_uniform_gamma1_buf(poly *a,
        uint8_t *buf,
        const uint8_t seed[CRHBYTES],
        uint16_t nonce) {
    unsigned int nblocks = (unsigned int)((POLYZ_PACKEDBYTES + STREAM256_BLOCKBYTES - 1) / STREAM256_BLOCKBYTES);
    int rc = OP_FAILURE;

    if (OP_xof_start(OP_ALG_SHAKE256, seed, CRHBYTES, (uint32_t)nonce, 2U) == OP_SUCCESS &&
        OP_xof_squeeze(buf, nblocks * STREAM256_BLOCKBYTES, 0) == OP_SUCCESS) {
        f_polyz_unpack(a, buf);
        rc = OP_SUCCESS;
    }

    mldsa_zeroize(buf, nblocks * STREAM256_BLOCKBYTES);
    return rc;
}

void poly_uniform_gamma1(poly *a,
        const uint8_t seed[CRHBYTES],
        uint16_t nonce) {
    uint32_t buf_words[(POLY_UNIFORM_GAMMA1_MAX_NBLOCKS * STREAM256_BLOCKBYTES) / 4U];
    (void)poly_uniform_gamma1_buf(a, (uint8_t *)buf_words, seed, nonce);
}

int poly_challenge_buf(poly *c, uint8_t *buf, shake256incctx *state, const uint8_t seed[]) {
    unsigned int i, b, pos;
    uint64_t signs;
    (void)state;

    if (OP_xof_start(OP_ALG_SHAKE256, seed, CTILDEBYTES, 0U, 0U) != OP_SUCCESS ||
        OP_xof_squeeze(buf, SHAKE256_RATE, 0) != OP_SUCCESS) {
        return OP_FAILURE;
    }

    signs = 0;
    for (i = 0; i < 8; ++i) {
        signs |= (uint64_t)buf[i] << (8 * i);
    }
    pos = 8;

    for (i = 0; i < N; ++i) {
        c->coeffs[i] = 0;
    }
    for (i = N - TAU; i < N; ++i) {
        do {
            if (pos >= SHAKE256_RATE) {
                if (OP_xof_squeeze(buf, SHAKE256_RATE, 0) != OP_SUCCESS) {
                    return OP_FAILURE;
                }
                pos = 0;
            }

            b = buf[pos++];
        } while (b > i);

        c->coeffs[i] = c->coeffs[b];
        c->coeffs[b] = (int32_t)(1 - 2 * (signs & 1));
        signs >>= 1;
    }
    return OP_SUCCESS;
}

void poly_challenge(poly *c, const uint8_t seed[]) {
    uint32_t buf_words[SHAKE256_RATE / 4U];
    shake256incctx state;
    (void)poly_challenge_buf(c, (uint8_t *)buf_words, &state, seed);
}

void polyt1_pack(uint8_t *r, const poly *a) {
    unsigned int i;

    for (i = 0; i < N / 4; ++i) {
        r[5 * i + 0] = (uint8_t)(a->coeffs[4 * i + 0] >> 0);
        r[5 * i + 1] = (uint8_t)((a->coeffs[4 * i + 0] >> 8) | (a->coeffs[4 * i + 1] << 2));
        r[5 * i + 2] = (uint8_t)((a->coeffs[4 * i + 1] >> 6) | (a->coeffs[4 * i + 2] << 4));
        r[5 * i + 3] = (uint8_t)((a->coeffs[4 * i + 2] >> 4) | (a->coeffs[4 * i + 3] << 6));
        r[5 * i + 4] = (uint8_t)(a->coeffs[4 * i + 3] >> 2);
    }
}

void polyt1_unpack(poly *r, const uint8_t *a) {
    unsigned int i;

    for (i = 0; i < N / 4; ++i) {
        uint32_t b0 = a[5 * i + 0];
        uint32_t b1 = a[5 * i + 1];
        uint32_t b2 = a[5 * i + 2];
        uint32_t b3 = a[5 * i + 3];
        uint32_t b4 = a[5 * i + 4];

        r->coeffs[4 * i + 0] = (int32_t)((b0 | (b1 << 8)) & 0x3FFU);
        r->coeffs[4 * i + 1] = (int32_t)(((b1 >> 2) | (b2 << 6)) & 0x3FFU);
        r->coeffs[4 * i + 2] = (int32_t)(((b2 >> 4) | (b3 << 4)) & 0x3FFU);
        r->coeffs[4 * i + 3] = (int32_t)(((b3 >> 6) | (b4 << 2)) & 0x3FFU);
    }
}

void polyt0_pack(uint8_t *r, const poly *a) {
    unsigned int i;
    uint32_t t[8];

    for (i = 0; i < N / 8; ++i) {
        t[0] = (1 << (D - 1)) - a->coeffs[8 * i + 0];
        t[1] = (1 << (D - 1)) - a->coeffs[8 * i + 1];
        t[2] = (1 << (D - 1)) - a->coeffs[8 * i + 2];
        t[3] = (1 << (D - 1)) - a->coeffs[8 * i + 3];
        t[4] = (1 << (D - 1)) - a->coeffs[8 * i + 4];
        t[5] = (1 << (D - 1)) - a->coeffs[8 * i + 5];
        t[6] = (1 << (D - 1)) - a->coeffs[8 * i + 6];
        t[7] = (1 << (D - 1)) - a->coeffs[8 * i + 7];

        r[13 * i + 0]  = (uint8_t)t[0];
        r[13 * i + 1]  = (uint8_t)((t[0] >> 8) | (t[1] << 5));
        r[13 * i + 2]  = (uint8_t)(t[1] >> 3);
        r[13 * i + 3]  = (uint8_t)((t[1] >> 11) | (t[2] << 2));
        r[13 * i + 4]  = (uint8_t)((t[2] >> 6) | (t[3] << 7));
        r[13 * i + 5]  = (uint8_t)(t[3] >> 1);
        r[13 * i + 6]  = (uint8_t)((t[3] >> 9) | (t[4] << 4));
        r[13 * i + 7]  = (uint8_t)(t[4] >> 4);
        r[13 * i + 8]  = (uint8_t)((t[4] >> 12) | (t[5] << 1));
        r[13 * i + 9]  = (uint8_t)((t[5] >> 7) | (t[6] << 6));
        r[13 * i + 10] = (uint8_t)(t[6] >> 2);
        r[13 * i + 11] = (uint8_t)((t[6] >> 10) | (t[7] << 3));
        r[13 * i + 12] = (uint8_t)(t[7] >> 5);
    }
}

void polyt0_unpack(poly *r, const uint8_t *a) {
    unsigned int i;
    const int32_t half_d = (1 << (D - 1));

    for (i = 0; i < N / 8; ++i) {
        uint32_t b0  = a[13 * i + 0];
        uint32_t b1  = a[13 * i + 1];
        uint32_t b2  = a[13 * i + 2];
        uint32_t b3  = a[13 * i + 3];
        uint32_t b4  = a[13 * i + 4];
        uint32_t b5  = a[13 * i + 5];
        uint32_t b6  = a[13 * i + 6];
        uint32_t b7  = a[13 * i + 7];
        uint32_t b8  = a[13 * i + 8];
        uint32_t b9  = a[13 * i + 9];
        uint32_t b10 = a[13 * i + 10];
        uint32_t b11 = a[13 * i + 11];
        uint32_t b12 = a[13 * i + 12];

        r->coeffs[8 * i + 0] = half_d - (int32_t)((b0 | (b1 << 8)) & 0x1FFFU);
        r->coeffs[8 * i + 1] = half_d - (int32_t)(((b1 >> 5) | (b2 << 3) | (b3 << 11)) & 0x1FFFU);
        r->coeffs[8 * i + 2] = half_d - (int32_t)(((b3 >> 2) | (b4 << 6)) & 0x1FFFU);
        r->coeffs[8 * i + 3] = half_d - (int32_t)(((b4 >> 7) | (b5 << 1) | (b6 << 9)) & 0x1FFFU);
        r->coeffs[8 * i + 4] = half_d - (int32_t)(((b6 >> 4) | (b7 << 4) | (b8 << 12)) & 0x1FFFU);
        r->coeffs[8 * i + 5] = half_d - (int32_t)(((b8 >> 1) | (b9 << 7)) & 0x1FFFU);
        r->coeffs[8 * i + 6] = half_d - (int32_t)(((b9 >> 6) | (b10 << 2) | (b11 << 10)) & 0x1FFFU);
        r->coeffs[8 * i + 7] = half_d - (int32_t)(((b11 >> 3) | (b12 << 5)) & 0x1FFFU);
    }
}

#include <stdint.h>
#include "cbd.h"
#include "compat.h"
#include "ntt.h"
#include "params.h"
#include "poly.h"
#include "poly_def.h"
#include "mlkem512_poly.h"
#include "mlkem1024_poly.h"
#include "reduce.h"
#include "symmetric.h"
#include "verify.h"
#include "operator_interface.h"

struct PolyFunctions const *polyfuncs[] = {
#if ENABLE_MLKEM_512
    &mlkem512_poly_funcs,
#endif
#if ENABLE_MLKEM_768
    &mlkem512_poly_funcs,
#endif
#if ENABLE_MLKEM_1024
    &mlkem1024_poly_funcs
#endif
};

void poly_tobytes(uint8_t r[KYBER_POLYBYTES], const poly *a) {
    const int16_t *c = a->coeffs;
    for (size_t i = 0; i < KYBER_N / 2; ++i) {
        uint16_t t0 = (uint16_t)caddq(c[2 * i + 0]);
        uint16_t t1 = (uint16_t)caddq(c[2 * i + 1]);
        r[3 * i + 0] = (uint8_t)(t0 >> 0);
        r[3 * i + 1] = (uint8_t)((t0 >> 8) | (t1 << 4));
        r[3 * i + 2] = (uint8_t)(t1 >> 4);
    }
}

void poly_frombytes(poly *r, const uint8_t a[KYBER_POLYBYTES]) {
    int16_t *c = r->coeffs;
    for (size_t i = 0; i < KYBER_N / 2; ++i) {
        uint16_t b0 = a[3 * i + 0];
        uint16_t b1 = a[3 * i + 1];
        uint16_t b2 = a[3 * i + 2];
        c[2 * i + 0] = (int16_t)((b0 | (b1 << 8)) & 0xFFFU);
        c[2 * i + 1] = (int16_t)(((b1 >> 4) | (b2 << 4)) & 0xFFFU);
    }
}

void poly_frommsg(poly *r, const uint8_t msg[KYBER_INDCPA_MSGBYTES]) {
    int16_t *c = r->coeffs;
    for (size_t i = 0; i < KYBER_N / 8; ++i) {
        uint32_t mb = msg[i];
        for (size_t j = 0; j < 8; ++j) {
            uint32_t bit = (mb >> j) & 1U;
            PQCLEAN_PREVENT_BRANCH_HACK(bit);
            c[8 * i + j] = (int16_t)((0U - bit) & (uint32_t)((KYBER_Q + 1) / 2));
        }
    }
}

void poly_tomsg(uint8_t msg[KYBER_INDCPA_MSGBYTES], const poly *a) {
    const int16_t *c = a->coeffs;
    for (unsigned int i = 0; i < KYBER_N / 8; ++i) {
        uint32_t m = 0;
        for (unsigned int j = 0; j < 8; ++j) {
            uint32_t t = (uint32_t)(int32_t)c[8 * i + j];
            t = (((t << 1) + 1665U) * 80635U) >> 28;
            m |= (t & 1U) << j;
        }
        msg[i] = (uint8_t)m;
    }
}

void poly_getnoise_eta1(poly *r, const uint8_t seed[KYBER_SYMBYTES], uint8_t nonce) {
    uint8_t buf[3 * KYBER_N / 4] MLKEM_ALIGN4;
    size_t len = (size_t)KYBER_ETA1 * (KYBER_N / 4);
    prf(buf, len, seed, nonce);
    poly_cbd_eta1(r, buf);
    verify_zeroize(buf, len);
}

void poly_getnoise_eta2(poly *r, const uint8_t seed[KYBER_SYMBYTES], uint8_t nonce) {
    uint8_t buf[KYBER_ETA2 * KYBER_N / 4] MLKEM_ALIGN4;
    prf(buf, sizeof(buf), seed, nonce);
    poly_cbd_eta2(r, buf);
    verify_zeroize(buf, sizeof(buf));
}

void poly_ntt(poly *r) {
    for (size_t i = 0; i < KYBER_N; ++i) {
        r->coeffs[i] = caddq(barrett_reduce(r->coeffs[i]));
    }
    OP_ntt_load(0U, r->coeffs);
    OP_ntt_op(OP_NTT_FWD, 0U, 0U, 0U, 0);
    OP_ntt_store(r->coeffs, 0U);
}

void poly_invntt_tomont(poly *r) {
    for (size_t i = 0; i < KYBER_N; ++i) {
        r->coeffs[i] = caddq(barrett_reduce(r->coeffs[i]));
    }
    OP_ntt_load(0U, r->coeffs);
    OP_ntt_op(OP_NTT_INV, 0U, 0U, 0U, 0);
    OP_ntt_store(r->coeffs, 0U);
}

void poly_basemul_montgomery(poly *r, const poly *a, const poly *b) {
    for (size_t i = 0; i < KYBER_N / 4; ++i) {
        basemul(&r->coeffs[4 * i], &a->coeffs[4 * i], &b->coeffs[4 * i], zetas[64 + i]);
        basemul(&r->coeffs[4 * i + 2], &a->coeffs[4 * i + 2], &b->coeffs[4 * i + 2], -zetas[64 + i]);
    }
}

void poly_tomont(poly *r) {
    /* (-1036) * 2^-16 == 2^32 == 1353 (mod 3329), matching 32-bit Montgomery domain. */
    for (size_t i = 0; i < KYBER_N; ++i) {
        r->coeffs[i] = caddq(montgomery_reduce((int32_t)r->coeffs[i] * (-1036)));
    }
}

void poly_reduce(poly *r) {
    for (size_t i = 0; i < KYBER_N; ++i) {
        r->coeffs[i] = barrett_reduce(r->coeffs[i]);
    }
}

void poly_add(poly *r, const poly *a, const poly *b) {
    for (size_t i = 0; i < KYBER_N; ++i) {
        r->coeffs[i] = (int16_t)(a->coeffs[i] + b->coeffs[i]);
    }
}

void poly_sub(poly *r, const poly *a, const poly *b) {
    for (size_t i = 0; i < KYBER_N; ++i) {
        r->coeffs[i] = (int16_t)(a->coeffs[i] - b->coeffs[i]);
    }
}

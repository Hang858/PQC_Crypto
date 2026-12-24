/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Shared polynomial operations and module-vector traversal.
 */
#include <string.h>

#include "ct.h"
#include "endian.h"
#include "poly.h"
#include "symmetric.h"

int poly_challenge(poly *c, const unsigned char seed[BIT_CHALLENGEBYTES])
{
    unsigned int i, b, pos;
    uint8_t buf[BIT_XOF256_RATE];
    uint8_t sign_bits[(BIT_TAU + 7) / 8];
    bit_xof256_ctx ctx;

    bit_xof256_ctx_init_dom(&ctx, BIT_DOM_BALL, seed, BIT_CHALLENGEBYTES);
    if (bit_xof256_ctx_squeezeblocks(&ctx, buf, 1) != 0) {
        bit_xof256_ctx_zeroize(&ctx);
        bit_zeroize(buf, sizeof(buf));
        return -1;
    }
    memcpy(sign_bits, buf, sizeof(sign_bits));
    BIT_CT_HAETAE_PUBLIC(sign_bits, sizeof(sign_bits));
    pos = (unsigned int)sizeof(sign_bits);

    bit_zeroize(c->coeffs, sizeof(c->coeffs));

    for (i = BIT_N - BIT_TAU; i < BIT_N; ++i) {
        do {
#if BIT_N == 256
            if (pos >= BIT_XOF256_RATE) {
                if (bit_xof256_ctx_squeezeblocks(&ctx, buf, 1) != 0) {
                    bit_xof256_ctx_zeroize(&ctx);
                    bit_zeroize(buf, sizeof(buf));
                    return -1;
                }
                pos = 0;
            }
            b = buf[pos++];
#else
            if (pos + 2 > BIT_XOF256_RATE) {
                if (bit_xof256_ctx_squeezeblocks(&ctx, buf, 1) != 0) {
                    bit_xof256_ctx_zeroize(&ctx);
                    bit_zeroize(buf, sizeof(buf));
                    return -1;
                }
                pos = 0;
            }
            b = load16_le(buf + pos) & (BIT_N - 1U);
            pos += 2;
#endif
            BIT_CT_HAETAE_PUBLIC(&b, sizeof(b));
        } while (b > i);

        c->coeffs[i] = c->coeffs[b];
        {
            unsigned int t = i - (BIT_N - BIT_TAU);
            c->coeffs[b] = (poly_coeff_t)(1 - 2 * (int)((sign_bits[t >> 3] >> (t & 7)) & 1U));
        }
    }
    bit_xof256_ctx_zeroize(&ctx);
    return 0;
}

void poly_mul_challenge_no_reduce(poly *result, const poly *a, const sparse_challenge *c)
{
    poly_coeff_t acc[BIT_N];
    const int32_t mask = -(int32_t)c->bflip;

    memset(acc, 0, sizeof(acc));
    for (int t = 0; t < BIT_TAU; t++) {
        int i = c->pos[t];
        if (c->sign[t] > 0) {
            for (int j = 0; j < BIT_N - i; j++)
                acc[i + j] = (poly_coeff_t)(acc[i + j] + a->coeffs[j]);
            for (int j = BIT_N - i; j < BIT_N; j++)
                acc[i + j - BIT_N] = (poly_coeff_t)(acc[i + j - BIT_N] - a->coeffs[j]);
        } else {
            for (int j = 0; j < BIT_N - i; j++)
                acc[i + j] = (poly_coeff_t)(acc[i + j] - a->coeffs[j]);
            for (int j = BIT_N - i; j < BIT_N; j++)
                acc[i + j - BIT_N] = (poly_coeff_t)(acc[i + j - BIT_N] + a->coeffs[j]);
        }
    }
    for (int i = 0; i < BIT_N; i++)
        result->coeffs[i] = (poly_coeff_t)(((int32_t)acc[i] ^ mask) - mask);
}

void polyvecl_mul_challenge_no_reduce(polyvecl *result, const polyvecl *a,
                                      const sparse_challenge *c)
{
    for (int i = 0; i < BIT_L; i++)
        poly_mul_challenge_no_reduce(&result->vec[i], &a->vec[i], c);
}

void polyveck_mul_challenge_no_reduce(polyveck *result, const polyveck *a,
                                      const sparse_challenge *c)
{
    for (int i = 0; i < BIT_K; i++)
        poly_mul_challenge_no_reduce(&result->vec[i], &a->vec[i], c);
}

int poly_reject_highbits_bimodal(const poly *w1, const poly *w0, const sparse_challenge *c)
{
    uint32_t reject_flag = 0;
    const int32_t signed_one = 1 - 2 * (int32_t)c->bflip;

    for (int t = 0; t < BIT_TAU; t++) {
        int i = c->pos[t];
        poly_coeff_t hb;
        poly_coeff_t w_prime_val =
            (poly_coeff_t)((int32_t)w0->coeffs[i] + (int32_t)c->sign[t] * signed_one);
        decompose_hint(&hb, w_prime_val);
        reject_flag |= (uint32_t)((poly_ucoeff_t)w1->coeffs[i] ^ (poly_ucoeff_t)hb);
    }
    return reject_flag != 0;
}

void poly_canonicalize(poly *b)
{
    for (int i = 0; i < BIT_N; i++)
        b->coeffs[i] = (poly_coeff_t)reduce_to_unsigned(b->coeffs[i]);
}

void polyveck_canonicalize(polyveck *b)
{
    for (int i = 0; i < BIT_K; i++)
        poly_canonicalize(&b->vec[i]);
}

void polyvecl_to_ntt(polyvecl_ntt *result, const polyvecl *v)
{
    for (int i = 0; i < BIT_L; i++)
        poly_to_ntt(&result->vec[i], &v->vec[i]);
}

void polyvecy_y1_to_ntt(polyvecl_ntt *result, const polyvecy *y)
{
    for (int i = 0; i < BIT_L; i++)
        poly_to_ntt(&result->vec[i], &y->vec[1 + i]);
}

void polyveck_add_small(polyveck *result, const polyveck *a, const polyveck *small)
{
    for (int i = 0; i < BIT_K; i++)
        poly_add_small(&result->vec[i], &a->vec[i], &small->vec[i]);
}

void polyveck_highbits(polyveck *w1, const polyveck *w)
{
    for (int i = 0; i < BIT_K; i++)
        poly_highbits(&w1->vec[i], &w->vec[i]);
}

void polyveck_pack_w1(unsigned char *r, const polyveck *w1)
{
    for (int i = 0; i < BIT_K; i++)
        poly_pack_w1(r + i * BIT_POLY_W1_BYTES, &w1->vec[i]);
}

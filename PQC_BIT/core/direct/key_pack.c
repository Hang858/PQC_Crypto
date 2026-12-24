/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Public- and secret-key bit packing.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ct.h"
#include "endian.h"
#include "packing.h"

#if BIT_BACKEND_AVX2
#include "key_pack_avx2.h"
#endif

BIT_STATIC_ASSERT((((BIT_L + BIT_K) * BIT_N / 4) % 8) == 0, small_secret_whole_u64);

/* ==========================================================================
 * 1. Public-Key Polynomial Packing (12 to 15 bits)
 * ========================================================================== */
#if BIT_PUBLIC_COEFF_BITS == 12
static void pack_poly_public(unsigned char *out, const poly *a)
{
    for (int i = 0; i < BIT_N; i += 8, out += 12) {
        uint64_t lo = (uint64_t)(uint16_t)a->coeffs[i] |
                      ((uint64_t)(uint16_t)a->coeffs[i + 1] << 12) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 2] << 24) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 3] << 36) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 4] << 48) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 5] << 60);
        uint32_t hi = (uint32_t)((uint16_t)a->coeffs[i + 5] >> 4) |
                      ((uint32_t)(uint16_t)a->coeffs[i + 6] << 8) |
                      ((uint32_t)(uint16_t)a->coeffs[i + 7] << 20);
        store64_le(out, lo);
        store32_le(out + 8, hi);
    }
}
#elif BIT_PUBLIC_COEFF_BITS == 13
static void pack_poly_public(unsigned char *out, const poly *a)
{
    for (int i = 0; i < BIT_N; i += 8, out += 13) {
        uint64_t lo = (uint64_t)(uint16_t)a->coeffs[i] |
                      ((uint64_t)(uint16_t)a->coeffs[i + 1] << 13) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 2] << 26) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 3] << 39) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 4] << 52);
        uint64_t hi = ((uint64_t)(uint16_t)a->coeffs[i + 4] >> 12) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 5] << 1) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 6] << 14) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 7] << 27);
        store64_le(out, lo);
        store32_le(out + 8, (uint32_t)hi);
        out[12] = (uint8_t)(hi >> 32);
    }
}
#elif BIT_PUBLIC_COEFF_BITS == 14
static void pack_poly_public(unsigned char *out, const poly *a)
{
    for (int i = 0; i < BIT_N; i += 4, out += 7) {
        uint64_t word = (uint64_t)(uint16_t)a->coeffs[i] |
                        ((uint64_t)(uint16_t)a->coeffs[i + 1] << 14) |
                        ((uint64_t)(uint16_t)a->coeffs[i + 2] << 28) |
                        ((uint64_t)(uint16_t)a->coeffs[i + 3] << 42);
        store32_le(out, (uint32_t)word);
        store16_le(out + 4, (uint16_t)(word >> 32));
        out[6] = (uint8_t)(word >> 48);
    }
}
#elif BIT_PUBLIC_COEFF_BITS == 15
static void pack_poly_public(unsigned char *out, const poly *a)
{
    for (int i = 0; i < BIT_N; i += 8, out += 15) {
        uint64_t lo = (uint64_t)(uint16_t)a->coeffs[i] |
                      ((uint64_t)(uint16_t)a->coeffs[i + 1] << 15) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 2] << 30) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 3] << 45) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 4] << 60);
        uint64_t hi = ((uint64_t)(uint16_t)a->coeffs[i + 4] >> 4) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 5] << 11) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 6] << 26) |
                      ((uint64_t)(uint16_t)a->coeffs[i + 7] << 41);
        store64_le(out, lo);
        store32_le(out + 8, (uint32_t)hi);
        out[12] = (uint8_t)(hi >> 32);
        out[13] = (uint8_t)(hi >> 40);
        out[14] = (uint8_t)(hi >> 48);
    }
}
#endif

#if !BIT_BACKEND_AVX2
#if BIT_PUBLIC_COEFF_BITS == 12
static int unpack_poly_public(poly *r, const unsigned char *in)
{
    uint32_t bad = 0;
    for (int i = 0; i < BIT_N; i += 8, in += 12) {
        uint64_t lo = load64_le(in);
        uint32_t hi = load32_le(in + 8);
        r->coeffs[i + 0] = (poly_coeff_t)(lo & 4095U);
        r->coeffs[i + 1] = (poly_coeff_t)((lo >> 12) & 4095U);
        r->coeffs[i + 2] = (poly_coeff_t)((lo >> 24) & 4095U);
        r->coeffs[i + 3] = (poly_coeff_t)((lo >> 36) & 4095U);
        r->coeffs[i + 4] = (poly_coeff_t)((lo >> 48) & 4095U);
        r->coeffs[i + 5] = (poly_coeff_t)(((lo >> 60) | ((uint64_t)hi << 4)) & 4095U);
        r->coeffs[i + 6] = (poly_coeff_t)((hi >> 8) & 4095U);
        r->coeffs[i + 7] = (poly_coeff_t)((hi >> 20) & 4095U);
        for (int j = 0; j < 8; j++)
            bad |= (uint32_t)(r->coeffs[i + j] >= BIT_Q);
    }
    BIT_CT_DECLASSIFY(&bad, sizeof(bad));
    return bad != 0 ? -1 : 0;
}
#elif BIT_PUBLIC_COEFF_BITS == 13
static int unpack_poly_public(poly *r, const unsigned char *in)
{
    uint32_t bad = 0;
    for (int i = 0; i < BIT_N; i += 8, in += 13) {
        uint64_t lo = load64_le(in);
        uint64_t hi = load32_le(in + 8) | ((uint64_t)in[12] << 32);
        r->coeffs[i + 0] = (poly_coeff_t)(lo & 8191U);
        r->coeffs[i + 1] = (poly_coeff_t)((lo >> 13) & 8191U);
        r->coeffs[i + 2] = (poly_coeff_t)((lo >> 26) & 8191U);
        r->coeffs[i + 3] = (poly_coeff_t)((lo >> 39) & 8191U);
        r->coeffs[i + 4] = (poly_coeff_t)(((lo >> 52) | (hi << 12)) & 8191U);
        r->coeffs[i + 5] = (poly_coeff_t)((hi >> 1) & 8191U);
        r->coeffs[i + 6] = (poly_coeff_t)((hi >> 14) & 8191U);
        r->coeffs[i + 7] = (poly_coeff_t)((hi >> 27) & 8191U);
        for (int j = 0; j < 8; j++)
            bad |= (uint32_t)(r->coeffs[i + j] >= BIT_Q);
    }
    BIT_CT_DECLASSIFY(&bad, sizeof(bad));
    return bad != 0 ? -1 : 0;
}
#elif BIT_PUBLIC_COEFF_BITS == 14
static int unpack_poly_public(poly *r, const unsigned char *in)
{
    uint32_t bad = 0;
    for (int i = 0; i < BIT_N; i += 4, in += 7) {
        uint64_t word = load48_le(in) | ((uint64_t)in[6] << 48);
        for (int j = 0; j < 4; ++j) {
            r->coeffs[i + j] = (poly_coeff_t)((word >> (14 * j)) & 16383U);
            bad |= (uint32_t)(r->coeffs[i + j] >= BIT_Q);
        }
    }
    BIT_CT_DECLASSIFY(&bad, sizeof(bad));
    return bad != 0 ? -1 : 0;
}
#else
static int unpack_poly_public(poly *r, const unsigned char *in)
{
    uint32_t bad = 0;
    for (int i = 0; i < BIT_N; i += 8, in += 15) {
        uint64_t lo = load64_le(in);
        uint64_t hi = load32_le(in + 8) | ((uint64_t)in[12] << 32) | ((uint64_t)in[13] << 40) |
                      ((uint64_t)in[14] << 48);
        r->coeffs[i + 0] = (int32_t)(lo & 32767U);
        r->coeffs[i + 1] = (int32_t)((lo >> 15) & 32767U);
        r->coeffs[i + 2] = (int32_t)((lo >> 30) & 32767U);
        r->coeffs[i + 3] = (int32_t)((lo >> 45) & 32767U);
        r->coeffs[i + 4] = (int32_t)(((lo >> 60) | (hi << 4)) & 32767U);
        r->coeffs[i + 5] = (int32_t)((hi >> 11) & 32767U);
        r->coeffs[i + 6] = (int32_t)((hi >> 26) & 32767U);
        r->coeffs[i + 7] = (int32_t)((hi >> 41) & 32767U);
        for (int j = 0; j < 8; j++)
            bad |= (uint32_t)(r->coeffs[i + j] >= BIT_Q);
    }
    BIT_CT_DECLASSIFY(&bad, sizeof(bad));
    return bad != 0 ? -1 : 0;
}
#endif
#endif

static void pack_polyveck_public(unsigned char *out, const polyveck *v)
{
    for (int i = 0; i < BIT_K; i++)
        pack_poly_public(out + i * BIT_POLY_PUBLIC_BYTES, &v->vec[i]);
}

static int unpack_polyveck_public(polyveck *v, const unsigned char *in)
{
    for (int i = 0; i < BIT_K; i++)
        if (unpack_poly_public(&v->vec[i], in + i * BIT_POLY_PUBLIC_BYTES) != 0)
            return -1;
    return 0;
}

/* ==========================================================================
 * 2. Ternary Secret-Key Packing ({-1, 0, 1} in 2 bits; code 10 reserved)
 * ========================================================================== */
static inline int small2_encoding_invalid(const unsigned char *in)
{
    uint64_t bad = 0;
    for (size_t i = 0; i < (BIT_L + BIT_K) * BIT_N / 4; i += 8) {
        uint64_t packed = load64_le(in + i);
        bad |= (packed >> 1) & ~packed;
    }
    uint32_t invalid = (bad & UINT64_C(0x5555555555555555)) != 0;
    BIT_CT_DECLASSIFY(&invalid, sizeof(invalid));
    return (int)invalid;
}

#if !BIT_BACKEND_AVX2
static void pack_poly_small2(unsigned char out[BIT_N / 4], const poly *a)
{
    for (int i = 0; i < BIT_N; i += 4) {
        out[i / 4] = (uint8_t)(((uint32_t)a->coeffs[i] & 3U) |
                               (((uint32_t)a->coeffs[i + 1] & 3U) << 2) |
                               (((uint32_t)a->coeffs[i + 2] & 3U) << 4) |
                               (((uint32_t)a->coeffs[i + 3] & 3U) << 6));
    }
}

static void unpack_poly_small2(poly *r, const unsigned char in[BIT_N / 4])
{
    for (int i = 0; i < BIT_N; i += 4) {
        uint8_t byte = in[i / 4];
        r->coeffs[i + 0] = (poly_coeff_t)(((int32_t)((uint32_t)(byte & 3U) << 30)) >> 30);
        r->coeffs[i + 1] = (poly_coeff_t)(((int32_t)((uint32_t)((byte >> 2) & 3U) << 30)) >> 30);
        r->coeffs[i + 2] = (poly_coeff_t)(((int32_t)((uint32_t)((byte >> 4) & 3U) << 30)) >> 30);
        r->coeffs[i + 3] = (poly_coeff_t)(((int32_t)((uint32_t)((byte >> 6) & 3U) << 30)) >> 30);
    }
}
#endif

void pack_pk(unsigned char *pk, const unsigned char *seed_A, const polyveck *public_vector)
{
    memcpy(pk, seed_A, BIT_SEEDBYTES);
    pack_polyveck_public(pk + BIT_SEEDBYTES, public_vector);
}

int unpack_pk(unsigned char *seed_A, polyveck *public_vector, const unsigned char *pk)
{
    memcpy(seed_A, pk, BIT_SEEDBYTES);
    return unpack_polyveck_public(public_vector, pk + BIT_SEEDBYTES);
}

void pack_sk(unsigned char *sk, const unsigned char *seed_A, const polyveck *public_vector,
             const unsigned char *prf_key, const unsigned char *tr, const polyvecl *s_0,
             const polyveck *e)
{
    memcpy(sk, seed_A, BIT_SEEDBYTES);
    sk += BIT_SEEDBYTES;
    pack_polyveck_public(sk, public_vector);
    sk += BIT_POLYVECK_PUBLIC_BYTES;
    memcpy(sk, prf_key, BIT_SEEDBYTES);
    sk += BIT_SEEDBYTES;
    memcpy(sk, tr, BIT_TRBYTES);
    sk += BIT_TRBYTES;
    for (int i = 0; i < BIT_L; ++i, sk += BIT_N / 4)
        pack_poly_small2(sk, &s_0->vec[i]);
    for (int i = 0; i < BIT_K; ++i, sk += BIT_N / 4)
        pack_poly_small2(sk, &e->vec[i]);
}

int unpack_sk(unsigned char *seed_A, polyveck *public_vector, unsigned char *prf_key,
              unsigned char *tr, polyvecl *s_0, polyveck *e, const unsigned char *sk)
{
    const size_t small_offset = 2 * BIT_SEEDBYTES + BIT_POLYVECK_PUBLIC_BYTES + BIT_TRBYTES;
    if (small2_encoding_invalid(sk + small_offset))
        return -1;

    memcpy(seed_A, sk, BIT_SEEDBYTES);
    sk += BIT_SEEDBYTES;
    if (unpack_polyveck_public(public_vector, sk) != 0)
        return -1;
    sk += BIT_POLYVECK_PUBLIC_BYTES;
    memcpy(prf_key, sk, BIT_SEEDBYTES);
    sk += BIT_SEEDBYTES;
    memcpy(tr, sk, BIT_TRBYTES);
    sk += BIT_TRBYTES;
    for (int i = 0; i < BIT_L; ++i, sk += BIT_N / 4)
        unpack_poly_small2(&s_0->vec[i], sk);
    for (int i = 0; i < BIT_K; ++i, sk += BIT_N / 4)
        unpack_poly_small2(&e->vec[i], sk);
    return 0;
}

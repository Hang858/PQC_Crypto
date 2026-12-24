#include "pke.h"
#include "parameters.h"
#include "encode.h"
#include "matrix.h"
#include "sample.h"
#include "fips202.h"
#include "random.h"
#include "pack.h"
#include "util.h"
#include "malloc.h"
#include <string.h>

int pke_keygen(uint8_t *pk, uint8_t *sk)
{
    const size_t s_elems = (size_t)SCLOUDPLUS_N * SCLOUDPLUS_NBAR;
    const size_t e_elems = (size_t)SCLOUDPLUS_M * SCLOUDPLUS_NBAR;
    uint16_t *S = (uint16_t *)malloc(s_elems * sizeof(uint16_t));
    uint16_t *E = (uint16_t *)malloc(e_elems * sizeof(uint16_t));
    uint8_t alpha[SCLOUDPLUS_KEYGEN_COINS_BYTES];
    uint8_t seed[SCLOUDPLUS_KEYGEN_EXPAND_BYTES];
    uint8_t *seedA = seed;
    uint8_t *r1 = seed + SCLOUDPLUS_SEEDA_BYTES;
    uint8_t *r2 = r1 + SCLOUDPLUS_KEYGEN_R1_BYTES;
    int rc = -1;

    if (S == NULL || E == NULL) {
        goto cleanup;
    }
    if (randombytes(alpha, SCLOUDPLUS_KEYGEN_COINS_BYTES) != 0) {
        goto cleanup;
    }
    scloudplus_F(seed, sizeof(seed), alpha, sizeof(alpha));
    if (sample_s(r1, SCLOUDPLUS_KEYGEN_R1_BYTES, S) != 0 ||
        sample_e(r2, SCLOUDPLUS_KEYGEN_R2_BYTES, E) != 0 ||
        mul_as_e(seedA, S, E, E) != 0) {
        goto cleanup;
    }
    pack_pk(E, pk);
    memcpy(pk + SCLOUDPLUS_PK - SCLOUDPLUS_SEEDA_BYTES, seedA, SCLOUDPLUS_SEEDA_BYTES);
    pack_sk(S, sk);
    rc = 0;

cleanup:
    if (S != NULL) {
        scloudplus_secure_zeroize(S, s_elems * sizeof(uint16_t));
        free(S);
    }
    if (E != NULL) {
        scloudplus_secure_zeroize(E, e_elems * sizeof(uint16_t));
        free(E);
    }
    scloudplus_secure_zeroize(alpha, sizeof(alpha));
    scloudplus_secure_zeroize(seed, sizeof(seed));
    return rc;
}

int pke_enc(const uint8_t *pk, const uint8_t *m, const uint8_t *coins, uint8_t *ct)
{
    const size_t s1_elems = (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_M;
    const size_t e1_elems = (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_N;
    const size_t e2_elems = (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_NBAR;
    uint16_t *S1 = (uint16_t *)malloc((s1_elems + 2u * e2_elems) * sizeof(uint16_t));
    uint16_t *E1 = (uint16_t *)malloc(e1_elems * sizeof(uint16_t));
    uint16_t *E2 = NULL;
    uint16_t *mu0 = NULL;
    uint8_t seed[SCLOUDPLUS_ENC_EXPAND_BYTES];
    const uint8_t *seedA = pk + SCLOUDPLUS_PK - SCLOUDPLUS_SEEDA_BYTES;
    uint8_t *r1 = seed;
    uint8_t *r2 = seed + SCLOUDPLUS_ENC_R1_BYTES;
    int rc = -1;

    if (S1 == NULL || E1 == NULL) {
        goto cleanup;
    }
    E2 = S1 + s1_elems;
    mu0 = E2 + e2_elems;
    scloudplus_F(seed, sizeof(seed), coins, SCLOUDPLUS_ENC_COINS_BYTES);
    if (sample_sp(r1, SCLOUDPLUS_ENC_R1_BYTES, S1) != 0 ||
        sample_e12(r2, SCLOUDPLUS_ENC_R2_BYTES, E1, E2) != 0) {
        goto cleanup;
    }
    msg_encode(m, mu0);
    if (mul_sa_e(seedA, S1, E1, E1) != 0) {
        goto cleanup;
    }
    pack_c1(E1, ct);
    unpack_pk(pk, E1);
    if (mul_sb_e(S1, E1, E2, E2) != 0) {
        goto cleanup;
    }
    mat_add(E2, mu0, (int)e2_elems, E2);
    pack_c2(E2, ct + SCLOUDPLUS_C1);
    rc = 0;

cleanup:
    if (S1 != NULL) {
        scloudplus_secure_zeroize(S1, (s1_elems + 2u * e2_elems) * sizeof(uint16_t));
        free(S1);
    }
    if (E1 != NULL) {
        scloudplus_secure_zeroize(E1, e1_elems * sizeof(uint16_t));
        free(E1);
    }
    scloudplus_secure_zeroize(seed, sizeof(seed));
    return rc;
}

int pke_dec(const uint8_t *sk, const uint8_t *ct, uint8_t *m)
{
    const size_t s_elems = (size_t)SCLOUDPLUS_N * SCLOUDPLUS_NBAR;
    const size_t c1_elems = (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_N;
    uint16_t *S = (uint16_t *)malloc(s_elems * sizeof(uint16_t));
    uint16_t *C1 = (uint16_t *)malloc(c1_elems * sizeof(uint16_t));
    uint16_t D[SCLOUDPLUS_MAX_MBAR * SCLOUDPLUS_MAX_NBAR];
    uint16_t C2[SCLOUDPLUS_MAX_MBAR * SCLOUDPLUS_MAX_NBAR];
    int rc = -1;

    if (S == NULL || C1 == NULL) {
        goto cleanup;
    }
    unpack_sk(sk, S);
    unpack_c1(ct, C1);
    if (mul_cs(C1, S, D) != 0) {
        goto cleanup;
    }
    scloudplus_secure_zeroize(S, s_elems * sizeof(uint16_t));
    free(S);
    S = NULL;
    scloudplus_secure_zeroize(C1, c1_elems * sizeof(uint16_t));
    free(C1);
    C1 = NULL;

    unpack_c2(ct + SCLOUDPLUS_C1, C2);
    mat_sub(C2, D, (int)(SCLOUDPLUS_MBAR * SCLOUDPLUS_NBAR), D);
    rc = msg_decode(D, m);

cleanup:
    if (S != NULL) {
        scloudplus_secure_zeroize(S, s_elems * sizeof(uint16_t));
        free(S);
    }
    if (C1 != NULL) {
        scloudplus_secure_zeroize(C1, c1_elems * sizeof(uint16_t));
        free(C1);
    }
    scloudplus_secure_zeroize(D, sizeof(D));
    scloudplus_secure_zeroize(C2, sizeof(C2));
    return rc;
}

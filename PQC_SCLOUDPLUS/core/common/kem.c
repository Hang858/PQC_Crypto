#include "kem.h"
#include "pke.h"
#include "parameters.h"
#include "fips202.h"
#include "util.h"
#include "random.h"
#include "malloc.h"
#include <string.h>

int scloud_kemkeygen(uint8_t *pk, uint8_t *sk)
{
    uint8_t z[SCLOUDPLUS_KEM_Z_BYTES];
    int rc = -1;

    if (randombytes(z, SCLOUDPLUS_KEM_Z_BYTES) != 0 ||
        pke_keygen(pk, sk) != 0) {
        goto cleanup;
    }
    memcpy(sk + SCLOUDPLUS_PKE_SK, pk, SCLOUDPLUS_PK);
    scloudplus_H(sk + SCLOUDPLUS_PKE_SK + SCLOUDPLUS_PK, pk, SCLOUDPLUS_PK);
    memcpy(sk + SCLOUDPLUS_KEM_SK - SCLOUDPLUS_KEM_Z_BYTES, z, SCLOUDPLUS_KEM_Z_BYTES);
    rc = 0;

cleanup:
    scloudplus_secure_zeroize(z, sizeof(z));
    return rc;
}

int scloud_kemencaps(const uint8_t *pk, uint8_t *ctx, uint8_t *ss)
{
    uint8_t m[SCLOUDPLUS_MAX_SS + SCLOUDPLUS_HASH_BYTES];
    uint8_t rk[SCLOUDPLUS_G_BYTES];
    int rc = -1;

    if (randombytes(m, SCLOUDPLUS_SS) != 0) {
        goto cleanup;
    }
    scloudplus_H(m + SCLOUDPLUS_SS, pk, SCLOUDPLUS_PK);
    scloudplus_G(rk, m, (size_t)SCLOUDPLUS_SS + SCLOUDPLUS_HASH_BYTES);
    if (pke_enc(pk, m, rk, ctx) != 0) {
        goto cleanup;
    }
    scloudplus_K_2(ss, SCLOUDPLUS_SS,
                   rk + SCLOUDPLUS_HASH_BYTES, SCLOUDPLUS_HASH_BYTES,
                   ctx, SCLOUDPLUS_CTX);
    rc = 0;

cleanup:
    scloudplus_secure_zeroize(m, sizeof(m));
    scloudplus_secure_zeroize(rk, sizeof(rk));
    return rc;
}

int scloud_kemdecaps(const uint8_t *sk, const uint8_t *ctx, uint8_t *ss)
{
    uint8_t m[SCLOUDPLUS_MAX_SS + SCLOUDPLUS_HASH_BYTES];
    uint8_t rk[SCLOUDPLUS_G_BYTES];
    uint8_t k_sel[SCLOUDPLUS_HASH_BYTES];
    uint8_t *ctx1 = (uint8_t *)malloc(SCLOUDPLUS_CTX);
    int rc = -1;

    if (ctx1 == NULL) {
        goto cleanup;
    }
    if (pke_dec(sk, ctx, m) != 0) {
        goto cleanup;
    }
    memcpy(m + SCLOUDPLUS_SS, sk + SCLOUDPLUS_PKE_SK + SCLOUDPLUS_PK, SCLOUDPLUS_HASH_BYTES);
    scloudplus_G(rk, m, (size_t)SCLOUDPLUS_SS + SCLOUDPLUS_HASH_BYTES);
    if (pke_enc(sk + SCLOUDPLUS_PKE_SK, m, rk, ctx1) != 0) {
        goto cleanup;
    }
    {
        uint8_t fail_mask = scloudplus_verify(ctx, ctx1, SCLOUDPLUS_CTX);
        scloudplus_cmov(k_sel,
                        rk + SCLOUDPLUS_HASH_BYTES,
                        sk + SCLOUDPLUS_KEM_SK - SCLOUDPLUS_KEM_Z_BYTES,
                        SCLOUDPLUS_HASH_BYTES,
                        fail_mask);
    }
    scloudplus_K_2(ss, SCLOUDPLUS_SS, k_sel, SCLOUDPLUS_HASH_BYTES, ctx, SCLOUDPLUS_CTX);
    rc = 0;

cleanup:
    if (ctx1 != NULL) {
        scloudplus_secure_zeroize(ctx1, SCLOUDPLUS_CTX);
        free(ctx1);
    }
    scloudplus_secure_zeroize(m, sizeof(m));
    scloudplus_secure_zeroize(rk, sizeof(rk));
    scloudplus_secure_zeroize(k_sel, sizeof(k_sel));
    return rc;
}

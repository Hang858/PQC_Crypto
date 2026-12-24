#ifndef PQC_ML_DSA_API_H
#define PQC_ML_DSA_API_H

#include <stddef.h>
#include <stdint.h>

#define ENABLE_MLDSA_44         1
#define ENABLE_MLDSA_65         1
#define ENABLE_MLDSA_87         1

typedef enum {
#if ENABLE_MLDSA_44
    MLDSA_44,
#endif
#if ENABLE_MLDSA_65
    MLDSA_65,
#endif
#if ENABLE_MLDSA_87
    MLDSA_87
#endif
} mldsa_level_t;

/* Maximum buffer sizes across all security levels (ML-DSA-44 values) */
#define MLDSA_44_PUBLICKEYBYTES_MAX    1312
#define MLDSA_44_SECRETKEYBYTES_MAX    2560
#define MLDSA_44_SIGNATUREBYTES_MAX    2420

/* Maximum buffer sizes across all security levels (ML-DSA-65 values) */
#define MLDSA_65_PUBLICKEYBYTES_MAX    1952
#define MLDSA_65_SECRETKEYBYTES_MAX    4032
#define MLDSA_65_SIGNATUREBYTES_MAX    3309

/* Maximum buffer sizes across all security levels (ML-DSA-87 values) */
#define MLDSA_87_PUBLICKEYBYTES_MAX    2592
#define MLDSA_87_SECRETKEYBYTES_MAX    4896
#define MLDSA_87_SIGNATUREBYTES_MAX    4627

int32_t MLDSA_init();

int MLDSA_crypto_sign_keypair(mldsa_level_t level, uint8_t *pk, uint8_t *sk);

int MLDSA_crypto_sign_keypair_seed(mldsa_level_t level, uint8_t *pk, uint8_t *sk, const uint8_t seed[32]);

int MLDSA_crypto_sign_signature_ctx(mldsa_level_t level, uint8_t *sig, size_t *siglen,
        const uint8_t *m, size_t mlen,
        const uint8_t *ctx, size_t ctxlen,
        const uint8_t *sk);

int MLDSA_crypto_sign_ctx(mldsa_level_t level, uint8_t *sm, size_t *smlen,
        const uint8_t *m, size_t mlen,
        const uint8_t *ctx, size_t ctxlen,
        const uint8_t *sk);

int MLDSA_crypto_sign_verify_ctx(mldsa_level_t level, const uint8_t *sig, size_t siglen,
        const uint8_t *m, size_t mlen,
        const uint8_t *ctx, size_t ctxlen,
        const uint8_t *pk);

int MLDSA_crypto_sign_open_ctx(mldsa_level_t level, uint8_t *m, size_t *mlen,
        const uint8_t *sm, size_t smlen,
        const uint8_t *ctx, size_t ctxlen,
        const uint8_t *pk);

int MLDSA_crypto_sign_signature(mldsa_level_t level, uint8_t *sig, size_t *siglen,
        const uint8_t *m, size_t mlen,
        const uint8_t *sk);

int MLDSA_crypto_sign(mldsa_level_t level, uint8_t *sm, size_t *smlen,
                                      const uint8_t *m, size_t mlen,
                                      const uint8_t *sk);

int MLDSA_crypto_sign_verify(mldsa_level_t level, const uint8_t *sig, size_t siglen,
        const uint8_t *m, size_t mlen,
        const uint8_t *pk);

int MLDSA_crypto_sign_open(mldsa_level_t level, uint8_t *m, size_t *mlen,
        const uint8_t *sm, size_t smlen,
        const uint8_t *pk);

#endif

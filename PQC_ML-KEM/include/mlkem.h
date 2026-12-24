#ifndef MLKEM_API_H
#define MLKEM_API_H

#include <stdint.h>

#define ENABLE_MLKEM_512         1
#define ENABLE_MLKEM_768         1
#define ENABLE_MLKEM_1024        1

typedef enum {
#if ENABLE_MLKEM_512
    MLKEM_512,
#endif
#if ENABLE_MLKEM_768
    MLKEM_768,
#endif
#if ENABLE_MLKEM_1024
    MLKEM_1024
#endif
} mlkem_level_t;

int32_t MLKEM_init();

int32_t MLKEM_crypto_kem_keypair(mlkem_level_t level, uint8_t *pk, uint8_t *sk);

int32_t MLKEM_crypto_kem_enc(mlkem_level_t level, uint8_t *ct, uint8_t *ss, const uint8_t *pk);

int32_t MLKEM_crypto_kem_dec(mlkem_level_t level, uint8_t *ss, const uint8_t *ct, const uint8_t *sk);

#endif

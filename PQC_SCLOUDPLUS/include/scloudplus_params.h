#ifndef PQC_SCLOUDPLUS_PARAMS_H
#define PQC_SCLOUDPLUS_PARAMS_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    SCLOUDPLUS_128 = 0,
    SCLOUDPLUS_192 = 1,
    SCLOUDPLUS_256 = 2
} scloudplus_level_t;

typedef struct {
    const char *algname;
    size_t secretkeybytes;
    size_t publickeybytes;
    size_t bytes;
    size_t ciphertextbytes;
    uint16_t l;
    uint16_t ss;
    uint16_t m;
    uint16_t n;
    uint16_t mbar;
    uint16_t nbar;
    uint16_t logq;
    uint16_t q;
    uint16_t q_mask;
    uint16_t tau;
    uint16_t secret_bd;
    uint16_t error_bd;
    uint16_t msg_scale_bits;
    uint16_t bw_k;
    uint16_t mu;
    uint16_t bw_n;
    uint16_t bw_complex;
    uint16_t subm;
    uint16_t a_bytes_per_row;
    uint16_t seeda_bytes;
    uint16_t hash_bytes;
    uint16_t g_bytes;
    uint16_t kem_z_bytes;
    uint16_t pke_sk;
    uint16_t pk;
    uint16_t c1;
    uint16_t c2;
    uint16_t ctx;
    uint16_t kem_sk;
    uint8_t sample_use_shake256;
    uint8_t is_rbw;
} scloudplus_params_t;

#define SCLOUDPLUS_MAX_PUBLIC_KEY_BYTES    16296u
#define SCLOUDPLUS_MAX_SECRET_KEY_BYTES    19680u
#define SCLOUDPLUS_MAX_CIPHERTEXT_BYTES    17925u
#define SCLOUDPLUS_MAX_SHARED_SECRET_BYTES 32u

extern const scloudplus_params_t *g_scloudplus_params;

const scloudplus_params_t *SCLOUDPLUS_get_params(scloudplus_level_t level);
int SCLOUDPLUS_select_level(scloudplus_level_t level);

int SCLOUDPLUS_crypto_kem_keypair(scloudplus_level_t level, uint8_t *pk, uint8_t *sk);
int SCLOUDPLUS_crypto_kem_enc(scloudplus_level_t level, uint8_t *ct, uint8_t *ss, const uint8_t *pk);
int SCLOUDPLUS_crypto_kem_dec(scloudplus_level_t level, uint8_t *ss, const uint8_t *ct, const uint8_t *sk);

#endif

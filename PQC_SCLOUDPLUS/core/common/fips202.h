#ifndef SCLOUDPLUS_FIPS202_H
#define SCLOUDPLUS_FIPS202_H

#include <stddef.h>
#include <stdint.h>

#define SHAKE128_RATE 168u
#define SHAKE256_RATE 136u
#define SHA3_512_RATE 72u
#define SCLOUDPLUS_OP_SHA3_STATE_U64 26u

typedef struct {
    uint64_t s[SCLOUDPLUS_OP_SHA3_STATE_U64];
} scloudplus_xof_state;

void scloudplus_shake_init(scloudplus_xof_state *st, uint8_t alg);
void scloudplus_shake_absorb(scloudplus_xof_state *st, uint8_t alg, const uint8_t *in, size_t inlen);
void scloudplus_shake_squeeze(scloudplus_xof_state *st, uint8_t alg, uint8_t *out, size_t outlen);

void shake128(uint8_t *out, size_t outlen, const uint8_t *in, size_t inlen);
void shake256(uint8_t *out, size_t outlen, const uint8_t *in, size_t inlen);

void scloudplus_F(uint8_t *output, size_t outlen, const uint8_t *input, size_t inlen);
void scloudplus_G(uint8_t *output, const uint8_t *input, size_t inlen);
void scloudplus_H(uint8_t *output, const uint8_t *input, size_t inlen);
void scloudplus_K(uint8_t *output, size_t outlen, const uint8_t *input, size_t inlen);
void scloudplus_K_2(uint8_t *output, size_t outlen,
                    const uint8_t *in1, size_t in1len,
                    const uint8_t *in2, size_t in2len);

#endif

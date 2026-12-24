/*
 * Header for fips202.c (Keccak / SHA-3 / SHAKE). Based on the public-domain
 * reference implementations by Ronny Van Keer (SUPERCOP) and the TweetFips202
 * authors (Gilles Van Assche, Daniel J. Bernstein, Peter Schwabe).
 * Public domain. Namespaced & extended with zero-copy 3-slice absorption.
 */
#ifndef FIPS202_H
#define FIPS202_H

#include <stddef.h>
#include <stdint.h>
#include "params.h"

#define SHAKE128_RATE 168
#define SHAKE256_RATE 136
#define SHA3_256_RATE 136
#define SHA3_384_RATE 104
#define SHA3_512_RATE 72

#define PQC_SHAKEINCCTX_BYTES (sizeof(uint64_t) * 26)
#define PQC_SHAKECTX_BYTES (sizeof(uint64_t) * 25)

typedef struct { uint64_t ctx[26]; } shake128incctx;
typedef struct { uint64_t ctx[25]; } shake128ctx;
typedef struct { uint64_t ctx[26]; } shake256incctx;
typedef struct { uint64_t ctx[25]; } shake256ctx;
typedef struct { uint64_t ctx[26]; } sha3_256incctx;
typedef struct { uint64_t ctx[26]; } sha3_384incctx;
typedef struct { uint64_t ctx[26]; } sha3_512incctx;

#define shake128_absorb          BIT_NAMESPACE(shake128_absorb)
#define shake128_squeezeblocks   BIT_NAMESPACE(shake128_squeezeblocks)
#define shake128_ctx_release     BIT_NAMESPACE(shake128_ctx_release)
#define shake128_ctx_clone       BIT_NAMESPACE(shake128_ctx_clone)
#define shake128_inc_init        BIT_NAMESPACE(shake128_inc_init)
#define shake128_inc_absorb      BIT_NAMESPACE(shake128_inc_absorb)
#define shake128_inc_finalize    BIT_NAMESPACE(shake128_inc_finalize)
#define shake128_inc_squeeze     BIT_NAMESPACE(shake128_inc_squeeze)
#define shake128_inc_ctx_clone   BIT_NAMESPACE(shake128_inc_ctx_clone)
#define shake128_inc_ctx_release BIT_NAMESPACE(shake128_inc_ctx_release)
#define shake128                 BIT_NAMESPACE(shake128)

#define shake256_absorb          BIT_NAMESPACE(shake256_absorb)
#define shake256_squeezeblocks   BIT_NAMESPACE(shake256_squeezeblocks)
#define shake256_ctx_release     BIT_NAMESPACE(shake256_ctx_release)
#define shake256_ctx_clone       BIT_NAMESPACE(shake256_ctx_clone)
#define shake256_inc_init        BIT_NAMESPACE(shake256_inc_init)
#define shake256_inc_absorb      BIT_NAMESPACE(shake256_inc_absorb)
#define shake256_inc_finalize    BIT_NAMESPACE(shake256_inc_finalize)
#define shake256_inc_squeeze     BIT_NAMESPACE(shake256_inc_squeeze)
#define shake256_inc_ctx_clone   BIT_NAMESPACE(shake256_inc_ctx_clone)
#define shake256_inc_ctx_release BIT_NAMESPACE(shake256_inc_ctx_release)
#define shake256                 BIT_NAMESPACE(shake256)
#define shake256_hash_3          BIT_NAMESPACE(shake256_hash_3)

#define sha3_256_inc_init        BIT_NAMESPACE(sha3_256_inc_init)
#define sha3_256_inc_absorb      BIT_NAMESPACE(sha3_256_inc_absorb)
#define sha3_256_inc_finalize    BIT_NAMESPACE(sha3_256_inc_finalize)
#define sha3_256_inc_ctx_clone   BIT_NAMESPACE(sha3_256_inc_ctx_clone)
#define sha3_256_inc_ctx_release BIT_NAMESPACE(sha3_256_inc_ctx_release)
#define sha3_256                 BIT_NAMESPACE(sha3_256)

#define sha3_384_inc_init        BIT_NAMESPACE(sha3_384_inc_init)
#define sha3_384_inc_absorb      BIT_NAMESPACE(sha3_384_inc_absorb)
#define sha3_384_inc_finalize    BIT_NAMESPACE(sha3_384_inc_finalize)
#define sha3_384_inc_ctx_clone   BIT_NAMESPACE(sha3_384_inc_ctx_clone)
#define sha3_384_inc_ctx_release BIT_NAMESPACE(sha3_384_inc_ctx_release)
#define sha3_384                 BIT_NAMESPACE(sha3_384)

#define sha3_512_inc_init        BIT_NAMESPACE(sha3_512_inc_init)
#define sha3_512_inc_absorb      BIT_NAMESPACE(sha3_512_inc_absorb)
#define sha3_512_inc_finalize    BIT_NAMESPACE(sha3_512_inc_finalize)
#define sha3_512_inc_ctx_clone   BIT_NAMESPACE(sha3_512_inc_ctx_clone)
#define sha3_512_inc_ctx_release BIT_NAMESPACE(sha3_512_inc_ctx_release)
#define sha3_512                 BIT_NAMESPACE(sha3_512)
#define sha3_512_hash_3          BIT_NAMESPACE(sha3_512_hash_3)

void shake128_absorb(shake128ctx *state, const uint8_t *input, size_t inlen);
void shake128_squeezeblocks(uint8_t *output, size_t nblocks, shake128ctx *state);
void shake128_ctx_release(shake128ctx *state);
void shake128_ctx_clone(shake128ctx *dest, const shake128ctx *src);
void shake128_inc_init(shake128incctx *state);
void shake128_inc_absorb(shake128incctx *state, const uint8_t *input, size_t inlen);
void shake128_inc_finalize(shake128incctx *state);
void shake128_inc_squeeze(uint8_t *output, size_t outlen, shake128incctx *state);
void shake128_inc_ctx_clone(shake128incctx *dest, const shake128incctx *src);
void shake128_inc_ctx_release(shake128incctx *state);
void shake128(uint8_t *output, size_t outlen, const uint8_t *input, size_t inlen);

void shake256_absorb(shake256ctx *state, const uint8_t *input, size_t inlen);
void shake256_squeezeblocks(uint8_t *output, size_t nblocks, shake256ctx *state);
void shake256_ctx_release(shake256ctx *state);
void shake256_ctx_clone(shake256ctx *dest, const shake256ctx *src);
void shake256_inc_init(shake256incctx *state);
void shake256_inc_absorb(shake256incctx *state, const uint8_t *input, size_t inlen);
void shake256_inc_finalize(shake256incctx *state);
void shake256_inc_squeeze(uint8_t *output, size_t outlen, shake256incctx *state);
void shake256_inc_ctx_clone(shake256incctx *dest, const shake256incctx *src);
void shake256_inc_ctx_release(shake256incctx *state);
void shake256(uint8_t *output, size_t outlen, const uint8_t *input, size_t inlen);

/* Embedded-friendly 64-bit word-streaming SHAKE256 / SHA3-512 over up to 3 slices
 * (uses only one 136-byte rate block on the stack with zero copy on full blocks). */
void shake256_hash_3(uint8_t *output, size_t outlen, const uint8_t *in0, size_t len0,
                     const uint8_t *in1, size_t len1, const uint8_t *in2, size_t len2);
void sha3_512_hash_3(uint8_t output[64], const uint8_t *in0, size_t len0,
                     const uint8_t *in1, size_t len1, const uint8_t *in2, size_t len2);

void sha3_256_inc_init(sha3_256incctx *state);
void sha3_256_inc_absorb(sha3_256incctx *state, const uint8_t *input, size_t inlen);
void sha3_256_inc_finalize(uint8_t *output, sha3_256incctx *state);
void sha3_256_inc_ctx_clone(sha3_256incctx *dest, const sha3_256incctx *src);
void sha3_256_inc_ctx_release(sha3_256incctx *state);
void sha3_256(uint8_t *output, const uint8_t *input, size_t inlen);

void sha3_384_inc_init(sha3_384incctx *state);
void sha3_384_inc_absorb(sha3_384incctx *state, const uint8_t *input, size_t inlen);
void sha3_384_inc_finalize(uint8_t *output, sha3_384incctx *state);
void sha3_384_inc_ctx_clone(sha3_384incctx *dest, const sha3_384incctx *src);
void sha3_384_inc_ctx_release(sha3_384incctx *state);
void sha3_384(uint8_t *output, const uint8_t *input, size_t inlen);

void sha3_512_inc_init(sha3_512incctx *state);
void sha3_512_inc_absorb(sha3_512incctx *state, const uint8_t *input, size_t inlen);
void sha3_512_inc_finalize(uint8_t *output, sha3_512incctx *state);
void sha3_512_inc_ctx_clone(sha3_512incctx *dest, const sha3_512incctx *src);
void sha3_512_inc_ctx_release(sha3_512incctx *state);
void sha3_512(uint8_t *output, const uint8_t *input, size_t inlen);

#endif /* FIPS202_H */

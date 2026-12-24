/*
 * Copyright (c) 2026 Hang Zhang.
 * Domain-separated symmetric primitive abstraction (SHAKE/SHA3 & untouched ICCS SM3).
 */
#ifndef BIT_INTERNAL_SYMMETRIC_H
#define BIT_INTERNAL_SYMMETRIC_H

#include <stddef.h>
#include <stdint.h>
#include "params.h"
#include "ct.h"

#if BIT_USE_SHAKE
#include "fips202.h"
#define BIT_XOF256_RATE SHAKE256_RATE
#define BIT_XOF128_RATE SHAKE128_RATE
#else
#define BIT_XOF256_RATE 32
#define BIT_XOF128_RATE 32
#endif

#define BIT_XOF256_STREAM_BLOCKBYTES 136

#if defined(BIT_DIRECT_OP_SHAKE)
#include "operator_interface.h"
typedef struct {
    uint64_t words[OP_STATE_SIZE_SHA3 / sizeof(uint64_t)];
    int status;
} bit_op_shake_state;
typedef bit_op_shake_state bit_xof128_state;
typedef bit_op_shake_state bit_xof256_state;
typedef bit_op_shake_state bit_xof256_ctx;
#endif

/* Explicit 2-byte domain separation prefix: { BIT_DOMAIN_PARAM, dom_id }. */
#define BIT_DOMAIN_BYTES 2U
enum {
    BIT_DOM_KEYGEN      = 0x01U, /* KeyGen root seed expansion: xi -> (seed_A, K, rho_key) */
    BIT_DOM_EXPAND_A    = 0x02U, /* Public matrix expansion: ExpandA(seed_A, col, row) */
    BIT_DOM_EXPAND_S    = 0x03U, /* Secret vector sampling: ExpandS(rho_key, LE16(nonce)) */
    BIT_DOM_TR          = 0x04U, /* Public-key hash: tr = H_tr(pk) */
    BIT_DOM_MSG         = 0x05U, /* Message digest: mu = H_msg(tr || m) */
    BIT_DOM_CHAL        = 0x06U, /* Challenge digest: c_seed = H_chal(...) */
    BIT_DOM_BALL        = 0x07U, /* Sparse challenge expansion: SampleInBall(c_seed) */
    BIT_DOM_SIGN_PRF    = 0x08U, /* Ordinary signing seed, with a sign-bit batch for SM3. */
    BIT_DOM_MASK        = 0x09U, /* Mask lanes for precomputation and SM3. */
    BIT_DOM_RESP_COIN   = 0x0AU, /* Response coin for precomputation and SM3. */
    BIT_DOM_SIGN_B      = 0x0BU, /* SM3 sign-bit batch expansion. */
    BIT_DOM_PRECOMP_TAG = 0x0CU, /* Offline precomputation key-binding tag: H(sk) */
    BIT_DOM_PRECOMP_PRF = 0x0DU, /* Offline precomputation PRF: (seed || b_byte) = PRF(K, rnd, dom) */
    BIT_DOM_SIGN_STREAM = 0x0EU  /* SHAKE signing candidate streams indexed by LE16(nonce). */
};

static inline void bit_write_domain(uint8_t dst[BIT_DOMAIN_BYTES], uint8_t dom_id)
{
    dst[0] = (uint8_t)BIT_DOMAIN_PARAM;
    dst[1] = dom_id;
}

#if !defined(BIT_DIRECT_OP_SHAKE)
typedef struct {
#if BIT_USE_SHAKE
    shake256ctx state;
#else
    const unsigned char *seed;
    size_t seed_len_bytes;
    uint32_t block;
    uint8_t dom_id;
#endif
    uint8_t leftover[BIT_XOF256_STREAM_BLOCKBYTES];
    size_t leftover_len;
    size_t leftover_pos;
    uint16_t nonce;
} bit_xof256_state;

typedef struct {
#if BIT_USE_SHAKE
    shake128ctx state;
    uint8_t leftover[SHAKE128_RATE];
    size_t leftover_len;
    size_t leftover_pos;
#else
    const unsigned char *seed;
    size_t seed_len_bytes;
    uint32_t block;
#endif
} bit_xof128_state;

typedef struct {
#if BIT_USE_SHAKE
    shake256ctx state;
#else
    const unsigned char *seed;
    size_t seed_len_bytes;
    uint32_t block;
    uint8_t dom_id;
#endif
} bit_xof256_ctx;
#endif

#define bit_hash_dom                 BIT_NAMESPACE(hash_dom)
#define bit_hash                     BIT_NAMESPACE(hash)
#define bit_hash_challenge           BIT_NAMESPACE(hash_challenge)
#define bit_hash_message             BIT_NAMESPACE(hash_message)
#define bit_keygen_expand            BIT_NAMESPACE(keygen_expand)
#define bit_sign_prf                 BIT_NAMESPACE(sign_prf)
#define bit_xof256                   BIT_NAMESPACE(xof256)
#define bit_xof256_dom_nonce         BIT_NAMESPACE(xof256_dom_nonce)
#define bit_xof256_init_dom          BIT_NAMESPACE(xof256_init_dom)
#define bit_xof256_squeeze           BIT_NAMESPACE(xof256_squeeze)
#define bit_xof256_zeroize           BIT_NAMESPACE(xof256_zeroize)
#define bit_xof256_ctx_init_dom      BIT_NAMESPACE(xof256_ctx_init_dom)
#define bit_xof256_ctx_squeezeblocks BIT_NAMESPACE(xof256_ctx_squeezeblocks)
#define bit_xof256_ctx_zeroize       BIT_NAMESPACE(xof256_ctx_zeroize)
#define bit_xof128_init              BIT_NAMESPACE(xof128_init)
#define bit_xof128_squeeze           BIT_NAMESPACE(xof128_squeeze)
#define bit_xof128_zeroize           BIT_NAMESPACE(xof128_zeroize)

#define bit_h256   bit_hash
#define bit_h256_2 bit_hash_message

int bit_hash_dom(uint8_t dom_id, uint8_t out[BIT_TRBYTES], const uint8_t *in, size_t inlen);
int bit_hash(uint8_t out[BIT_TRBYTES], const uint8_t *in, size_t inlen);
int bit_hash_challenge(uint8_t out[BIT_CHALLENGEBYTES], const uint8_t *in, size_t inlen);
int bit_hash_message(uint8_t out[BIT_MESSAGEBYTES], const uint8_t *in0, size_t inlen0,
                     const uint8_t *in1, size_t inlen1);

#if BIT_MODE == 512
typedef struct {
#if BIT_USE_SHAKE
    sha3_512incctx prefix;
#else
    uint8_t *input;
    size_t input_len;
#endif
} bit_challenge_ctx;

#define bit_challenge_init    BIT_NAMESPACE(challenge_init)
#define bit_challenge_hash    BIT_NAMESPACE(challenge_hash)
#define bit_challenge_release BIT_NAMESPACE(challenge_release)

int bit_challenge_init(bit_challenge_ctx *ctx, const uint8_t tr[BIT_TRBYTES],
                       const uint8_t *message, size_t message_len);
int bit_challenge_hash(uint8_t out[BIT_CHALLENGEBYTES], const bit_challenge_ctx *ctx,
                       const uint8_t commitment[BIT_POLYVECK_W1_BYTES]);
void bit_challenge_release(bit_challenge_ctx *ctx);
#endif

int bit_keygen_expand(uint8_t seed_A[BIT_SEEDBYTES], uint8_t prf_key[BIT_SEEDBYTES],
                      uint8_t rho_key[BIT_KEYGEN_RHO_BYTES], const uint8_t xi[BIT_SEEDBYTES]);
int bit_sign_prf(uint8_t mask_seed[BIT_MASK_SEEDBYTES], uint8_t *b_out, size_t b_outlen,
                 uint8_t dom_id, const uint8_t prf_key[BIT_SEEDBYTES], const uint8_t *rnd,
                 size_t rndlen, const uint8_t *mu, size_t mulen);

int bit_xof256(uint8_t *out, size_t outlen, const uint8_t *in, size_t inlen);
int bit_xof256_dom_nonce(uint8_t dom_id, uint8_t *out, size_t outlen, const uint8_t *seed,
                         size_t seedlen, uint16_t nonce);

void bit_xof256_init_dom(bit_xof256_state *st, uint8_t dom_id, const uint8_t *seed,
                         size_t seedlen, uint16_t nonce);
int bit_xof256_squeeze(bit_xof256_state *st, uint8_t *out, size_t outlen);
void bit_xof256_zeroize(bit_xof256_state *st);

void bit_xof256_ctx_init_dom(bit_xof256_ctx *ctx, uint8_t dom_id, const uint8_t *seed,
                             size_t seedlen);
int bit_xof256_ctx_squeezeblocks(bit_xof256_ctx *ctx, uint8_t *out, size_t nblocks);
void bit_xof256_ctx_zeroize(bit_xof256_ctx *ctx);

void bit_xof128_init(bit_xof128_state *st, const uint8_t *in, size_t inlen);
int bit_xof128_squeeze(bit_xof128_state *st, uint8_t *out, size_t outlen);
void bit_xof128_zeroize(bit_xof128_state *st);

#endif /* BIT_INTERNAL_SYMMETRIC_H */

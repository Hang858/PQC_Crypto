/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Domain-separated symmetric layer for SHAKE/SHA3 (zero-copy 64-bit word
 * absorption using only 136 B of stack) and untouched ICCS SM3 (auxfunc.h).
 */
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "symmetric.h"
#include "endian.h"
#if BIT_USE_SHAKE
#include "fips202.h"
#else
#include "auxfunc.h"
#endif

#if defined(BIT_DIRECT_OP_SHAKE)
static void op_shake_start(bit_op_shake_state *st, uint8_t alg)
{
    st->status = (OP_hash_init(alg, st->words, sizeof(st->words)) == OP_SUCCESS) ? 0 : -1;
}

static void op_shake_absorb(bit_op_shake_state *st, uint8_t alg, const uint8_t *in, size_t len)
{
    while (st->status == 0 && len != 0) {
        int chunk = len > INT_MAX ? INT_MAX : (int)len;
        if (OP_hash_absorb(alg, st->words, sizeof(st->words), in, chunk) != OP_SUCCESS)
            st->status = -1;
        in += chunk;
        len -= (size_t)chunk;
    }
}

static int op_shake_squeeze(bit_op_shake_state *st, uint8_t alg, uint8_t *out, size_t len)
{
    while (st->status == 0 && len != 0) {
        int chunk = len > INT_MAX ? INT_MAX : (int)len;
        if (OP_hash_squeeze(alg, st->words, sizeof(st->words), out, chunk) != OP_SUCCESS)
            st->status = -1;
        out += chunk;
        len -= (size_t)chunk;
    }
    return st->status;
}

static int op_hash_parts(uint8_t *out, size_t outlen,
                         const uint8_t *a, size_t alen, const uint8_t *b, size_t blen,
                         const uint8_t *c, size_t clen)
{
    bit_op_shake_state state;
    op_shake_start(&state, OP_ALG_SHAKE256);
    op_shake_absorb(&state, OP_ALG_SHAKE256, a, alen);
    op_shake_absorb(&state, OP_ALG_SHAKE256, b, blen);
    op_shake_absorb(&state, OP_ALG_SHAKE256, c, clen);
    int rc = op_shake_squeeze(&state, OP_ALG_SHAKE256, out, outlen);
    bit_zeroize(&state, sizeof(state));
    return rc;
}

static int op_hash_dom(uint8_t id, uint8_t *out, size_t outlen,
                       const uint8_t *a, size_t alen, const uint8_t *b, size_t blen)
{
    uint8_t domain[BIT_DOMAIN_BYTES];
    bit_write_domain(domain, id);
    return op_hash_parts(out, outlen, domain, sizeof(domain), a, alen, b, blen);
}
#endif

BIT_STATIC_ASSERT(BIT_MASK_SEEDBYTES >= BIT_KEYGEN_RHO_BYTES &&
                      BIT_MASK_SEEDBYTES >= BIT_SEEDBYTES,
                  mask_seed_dominates_seeds);

#if !BIT_USE_SHAKE
static int bit_sm3_fixed_hash(uint8_t *out, size_t outlen, const uint8_t *in, size_t inlen)
{
    if (inlen > ULLONG_MAX / 8ULL)
        return -1;
    if (outlen == 32)
        return sm3hash(256, in, (unsigned long long)inlen * 8ULL, out) == 0 ? 0 : -1;
    if (outlen != 64 || inlen > SIZE_MAX - 66 || inlen > (ULLONG_MAX - 528ULL) / 8ULL)
        return -1;
    return pseudohash(512, in, (unsigned long long)inlen * 8ULL, out) == 0 ? 0 : -1;
}

static int bit_sm3_fixed_hash_dom(uint8_t dom_id, uint8_t *out, size_t outlen, const uint8_t *in,
                                  size_t inlen)
{
    unsigned char buf[BIT_DOMAIN_BYTES + 1024];
    int status;

    if (inlen > SIZE_MAX - BIT_DOMAIN_BYTES)
        return -1;
    if (inlen <= 1024) {
        bit_write_domain(buf, dom_id);
        if (inlen != 0)
            memcpy(buf + BIT_DOMAIN_BYTES, in, inlen);
        status = bit_sm3_fixed_hash(out, outlen, buf, BIT_DOMAIN_BYTES + inlen);
        bit_zeroize(buf, BIT_DOMAIN_BYTES + inlen);
        return status;
    }
    size_t total = BIT_DOMAIN_BYTES + inlen;
    unsigned char *msg = malloc(total);
    if (msg == NULL)
        return -1;
    bit_write_domain(msg, dom_id);
    memcpy(msg + BIT_DOMAIN_BYTES, in, inlen);
    status = bit_sm3_fixed_hash(out, outlen, msg, total);
    bit_zeroize(msg, total);
    free(msg);
    return status;
}
#endif

int bit_hash_dom(uint8_t dom_id, uint8_t out[BIT_TRBYTES], const uint8_t *in, size_t inlen)
{
#if defined(BIT_DIRECT_OP_SHAKE)
    return op_hash_dom(dom_id, out, BIT_TRBYTES, in, inlen, NULL, 0);
#elif BIT_USE_SHAKE
    uint8_t dom[BIT_DOMAIN_BYTES];
    bit_write_domain(dom, dom_id);
#if BIT_MODE == 512
    sha3_512_hash_3(out, dom, sizeof(dom), in, inlen, NULL, 0);
#else
    shake256_hash_3(out, BIT_TRBYTES, dom, sizeof(dom), in, inlen, NULL, 0);
#endif
    return 0;
#else
    return bit_sm3_fixed_hash_dom(dom_id, out, BIT_TRBYTES, in, inlen);
#endif
}

int bit_hash(uint8_t out[BIT_TRBYTES], const uint8_t *in, size_t inlen)
{
    return bit_hash_dom(BIT_DOM_TR, out, in, inlen);
}

int bit_hash_challenge(uint8_t out[BIT_CHALLENGEBYTES], const uint8_t *in, size_t inlen)
{
#if defined(BIT_DIRECT_OP_SHAKE)
    return op_hash_dom(BIT_DOM_CHAL, out, BIT_CHALLENGEBYTES, in, inlen, NULL, 0);
#elif BIT_USE_SHAKE
    uint8_t dom[BIT_DOMAIN_BYTES];
    bit_write_domain(dom, BIT_DOM_CHAL);
#if BIT_MODE == 512
    sha3_512_hash_3(out, dom, sizeof(dom), in, inlen, NULL, 0);
#else
    shake256_hash_3(out, BIT_CHALLENGEBYTES, dom, sizeof(dom), in, inlen, NULL, 0);
#endif
    return 0;
#else
    return bit_sm3_fixed_hash_dom(BIT_DOM_CHAL, out, BIT_CHALLENGEBYTES, in, inlen);
#endif
}

int bit_hash_message(uint8_t out[BIT_MESSAGEBYTES], const uint8_t *in0, size_t inlen0,
                     const uint8_t *in1, size_t inlen1)
{
#if defined(BIT_DIRECT_OP_SHAKE)
    return op_hash_dom(BIT_DOM_MSG, out, BIT_MESSAGEBYTES, in0, inlen0, in1, inlen1);
#elif BIT_USE_SHAKE
    uint8_t dom[BIT_DOMAIN_BYTES];
    bit_write_domain(dom, BIT_DOM_MSG);
#if BIT_MODE == 512
    sha3_512_hash_3(out, dom, sizeof(dom), in0, inlen0, in1, inlen1);
#else
    shake256_hash_3(out, BIT_MESSAGEBYTES, dom, sizeof(dom), in0, inlen0, in1, inlen1);
#endif
    return 0;
#else
    unsigned char buf[BIT_DOMAIN_BYTES + 1024];
    int status;

    if (inlen0 > SIZE_MAX - BIT_DOMAIN_BYTES || inlen1 > SIZE_MAX - BIT_DOMAIN_BYTES - inlen0)
        return -1;
    size_t total = BIT_DOMAIN_BYTES + inlen0 + inlen1;
    if (total > ULLONG_MAX / 8ULL)
        return -1;
    if (total > sizeof(buf)) {
        unsigned char *msg = malloc(total);
        if (msg == NULL)
            return -1;
        bit_write_domain(msg, BIT_DOM_MSG);
        if (inlen0 != 0)
            memcpy(msg + BIT_DOMAIN_BYTES, in0, inlen0);
        if (inlen1 != 0)
            memcpy(msg + BIT_DOMAIN_BYTES + inlen0, in1, inlen1);
        status = bit_sm3_fixed_hash(out, BIT_MESSAGEBYTES, msg, total);
        bit_zeroize(msg, total);
        free(msg);
    } else {
        bit_write_domain(buf, BIT_DOM_MSG);
        if (inlen0 != 0)
            memcpy(buf + BIT_DOMAIN_BYTES, in0, inlen0);
        if (inlen1 != 0)
            memcpy(buf + BIT_DOMAIN_BYTES + inlen0, in1, inlen1);
        status = bit_sm3_fixed_hash(out, BIT_MESSAGEBYTES, buf, total);
        bit_zeroize(buf, total);
    }
    return status;
#endif
}

#if BIT_MODE == 512
int bit_challenge_init(bit_challenge_ctx *ctx, const uint8_t tr[BIT_TRBYTES],
                       const uint8_t *message, size_t message_len)
{
    uint8_t dom[BIT_DOMAIN_BYTES];
    uint8_t length[8];
    if (ctx == NULL)
        return -1;
    memset(ctx, 0, sizeof(*ctx));
    if (tr == NULL || (message == NULL && message_len != 0))
        return -1;
    bit_write_domain(dom, BIT_DOM_CHAL);
    store64_le(length, (uint64_t)message_len);
#if BIT_USE_SHAKE
    sha3_512_inc_init(&ctx->prefix);
    sha3_512_inc_absorb(&ctx->prefix, dom, sizeof(dom));
    sha3_512_inc_absorb(&ctx->prefix, tr, BIT_TRBYTES);
    sha3_512_inc_absorb(&ctx->prefix, length, sizeof(length));
    if (message_len != 0)
        sha3_512_inc_absorb(&ctx->prefix, message, message_len);
#else
    const size_t overhead = BIT_DOMAIN_BYTES + BIT_TRBYTES + sizeof(length) + BIT_POLYVECK_W1_BYTES;
    if (message_len > SIZE_MAX - overhead || message_len + overhead > ULLONG_MAX / 8ULL)
        return -1;
    ctx->input_len = message_len + overhead;
    ctx->input = malloc(ctx->input_len);
    if (ctx->input == NULL) {
        ctx->input_len = 0;
        return -1;
    }
    uint8_t *p = ctx->input;
    memcpy(p, dom, sizeof(dom));
    p += sizeof(dom);
    memcpy(p, tr, BIT_TRBYTES);
    p += BIT_TRBYTES;
    memcpy(p, length, sizeof(length));
    p += sizeof(length);
    if (message_len != 0)
        memcpy(p, message, message_len);
#endif
    return 0;
}

int bit_challenge_hash(uint8_t out[BIT_CHALLENGEBYTES], const bit_challenge_ctx *ctx,
                       const uint8_t commitment[BIT_POLYVECK_W1_BYTES])
{
#if BIT_USE_SHAKE
    sha3_512incctx state;
    sha3_512_inc_ctx_clone(&state, &ctx->prefix);
    sha3_512_inc_absorb(&state, commitment, BIT_POLYVECK_W1_BYTES);
    sha3_512_inc_finalize(out, &state);
    bit_zeroize(&state, sizeof(state));
    return 0;
#else
    if (ctx->input == NULL)
        return -1;
    memcpy(ctx->input + ctx->input_len - BIT_POLYVECK_W1_BYTES, commitment,
           BIT_POLYVECK_W1_BYTES);
    return bit_sm3_fixed_hash(out, BIT_CHALLENGEBYTES, ctx->input, ctx->input_len);
#endif
}

void bit_challenge_release(bit_challenge_ctx *ctx)
{
#if !BIT_USE_SHAKE
    if (ctx->input != NULL) {
        bit_zeroize(ctx->input, ctx->input_len);
        free(ctx->input);
    }
#endif
    bit_zeroize(ctx, sizeof(*ctx));
}
#endif /* BIT_MODE == 512 */

int bit_xof256(uint8_t *out, size_t outlen, const uint8_t *in, size_t inlen)
{
#if defined(BIT_DIRECT_OP_SHAKE)
    return op_hash_parts(out, outlen, in, inlen, NULL, 0, NULL, 0);
#elif BIT_USE_SHAKE
    shake256(out, outlen, in, inlen);
    return 0;
#else
    if (inlen > ULLONG_MAX / 8ULL || outlen > ULLONG_MAX / 8ULL)
        return -1;
    return pseudoXOF((unsigned long long)outlen * 8ULL, in, (unsigned long long)inlen * 8ULL,
                     out) == 0
               ? 0
               : -1;
#endif
}

int bit_keygen_expand(uint8_t seed_A[BIT_SEEDBYTES], uint8_t prf_key[BIT_SEEDBYTES],
                      uint8_t rho_key[BIT_KEYGEN_RHO_BYTES], const uint8_t xi[BIT_SEEDBYTES])
{
    enum { SEED_OFFSET = BIT_DOMAIN_BYTES + BIT_VARIANT_Q128 };
    uint8_t in[SEED_OFFSET + BIT_SEEDBYTES];
    uint8_t out[2 * BIT_SEEDBYTES + BIT_KEYGEN_RHO_BYTES];
    int status;

    bit_write_domain(in, BIT_DOM_KEYGEN);
#if BIT_VARIANT_Q128
    /* Bind the public matrix sampling profile to the root key derivation. */
    in[BIT_DOMAIN_BYTES] = BIT_MATRIX_COEFF_BITS;
#endif
    memcpy(in + SEED_OFFSET, xi, BIT_SEEDBYTES);
    status = bit_xof256(out, sizeof(out), in, sizeof(in));
    if (status == 0) {
        memcpy(seed_A, out, BIT_SEEDBYTES);
        memcpy(prf_key, out + BIT_SEEDBYTES, BIT_SEEDBYTES);
        memcpy(rho_key, out + 2 * BIT_SEEDBYTES, BIT_KEYGEN_RHO_BYTES);
    }
    bit_zeroize(in, sizeof(in));
    bit_zeroize(out, sizeof(out));
    return status;
}

int bit_sign_prf(uint8_t mask_seed[BIT_MASK_SEEDBYTES], uint8_t *b_out, size_t b_outlen,
                 uint8_t dom_id, const uint8_t prf_key[BIT_SEEDBYTES], const uint8_t *rnd,
                 size_t rndlen, const uint8_t *mu, size_t mulen)
{
    uint8_t outbuf[BIT_MASK_SEEDBYTES + 32];
    uint8_t msg[BIT_DOMAIN_BYTES + BIT_SEEDBYTES + 64 + BIT_MESSAGEBYTES];
    size_t off = 0;
    int status;

    if ((dom_id != BIT_DOM_SIGN_PRF && dom_id != BIT_DOM_PRECOMP_PRF) ||
        (rndlen != BIT_RND_BYTES && rndlen != 64U) || mulen != BIT_MESSAGEBYTES || b_outlen > 32U ||
        (b_outlen != 0 && b_out == NULL))
        return -1;

    bit_write_domain(msg + off, dom_id);
    off += BIT_DOMAIN_BYTES;
    memcpy(msg + off, prf_key, BIT_SEEDBYTES);
    off += BIT_SEEDBYTES;
    memcpy(msg + off, rnd, rndlen);
    off += rndlen;
    memcpy(msg + off, mu, mulen);
    off += mulen;

    status = bit_xof256(outbuf, BIT_MASK_SEEDBYTES + b_outlen, msg, off);
    bit_zeroize(msg, sizeof(msg));
    if (status == 0) {
        memcpy(mask_seed, outbuf, BIT_MASK_SEEDBYTES);
        if (b_outlen != 0)
            memcpy(b_out, outbuf + BIT_MASK_SEEDBYTES, b_outlen);
    }
    bit_zeroize(outbuf, sizeof(outbuf));
    return status;
}

int bit_xof256_dom_nonce(uint8_t dom_id, uint8_t *out, size_t outlen, const uint8_t *seed,
                         size_t seedlen, uint16_t nonce)
{
    uint8_t extseed[BIT_DOMAIN_BYTES + BIT_MASK_SEEDBYTES + sizeof(uint16_t)];
    int status;

    if (seedlen != BIT_SEEDBYTES && seedlen != BIT_KEYGEN_RHO_BYTES &&
        seedlen != BIT_MASK_SEEDBYTES)
        return -1;
    bit_write_domain(extseed, dom_id);
    memcpy(extseed + BIT_DOMAIN_BYTES, seed, seedlen);
    store16_le(extseed + BIT_DOMAIN_BYTES + seedlen, nonce);
    status = bit_xof256(out, outlen, extseed, BIT_DOMAIN_BYTES + seedlen + sizeof(uint16_t));
    bit_zeroize(extseed, sizeof(extseed));
    return status;
}

#if defined(BIT_DIRECT_OP_SHAKE)
void bit_xof256_init_dom(bit_xof256_state *st, uint8_t id, const uint8_t *seed,
                         size_t seedlen, uint16_t nonce)
{
    uint8_t input[BIT_DOMAIN_BYTES + BIT_MASK_SEEDBYTES + 2];
    bit_write_domain(input, id);
    memcpy(input + BIT_DOMAIN_BYTES, seed, seedlen);
    store16_le(input + BIT_DOMAIN_BYTES + seedlen, nonce);
    op_shake_start(st, OP_ALG_SHAKE256);
    op_shake_absorb(st, OP_ALG_SHAKE256, input, BIT_DOMAIN_BYTES + seedlen + 2);
    bit_zeroize(input, sizeof(input));
}

int bit_xof256_squeeze(bit_xof256_state *st, uint8_t *out, size_t outlen)
{
    return op_shake_squeeze(st, OP_ALG_SHAKE256, out, outlen);
}

void bit_xof256_zeroize(bit_xof256_state *st)
{
    bit_zeroize(st, sizeof(*st));
}

void bit_xof256_ctx_init_dom(bit_xof256_ctx *ctx, uint8_t id, const uint8_t *seed, size_t seedlen)
{
    uint8_t input[BIT_DOMAIN_BYTES + BIT_MASK_SEEDBYTES];
    bit_write_domain(input, id);
    memcpy(input + BIT_DOMAIN_BYTES, seed, seedlen);
    op_shake_start(ctx, OP_ALG_SHAKE256);
    op_shake_absorb(ctx, OP_ALG_SHAKE256, input, BIT_DOMAIN_BYTES + seedlen);
    bit_zeroize(input, sizeof(input));
}

int bit_xof256_ctx_squeezeblocks(bit_xof256_ctx *ctx, uint8_t *out, size_t nblocks)
{
    if (nblocks > SIZE_MAX / BIT_XOF256_RATE)
        return -1;
    return bit_xof256_squeeze(ctx, out, nblocks * BIT_XOF256_RATE);
}

void bit_xof256_ctx_zeroize(bit_xof256_ctx *ctx)
{
    bit_xof256_zeroize(ctx);
}

void bit_xof128_init(bit_xof128_state *st, const uint8_t *in, size_t inlen)
{
    op_shake_start(st, OP_ALG_SHAKE128);
    op_shake_absorb(st, OP_ALG_SHAKE128, in, inlen);
}

int bit_xof128_squeeze(bit_xof128_state *st, uint8_t *out, size_t outlen)
{
    return op_shake_squeeze(st, OP_ALG_SHAKE128, out, outlen);
}

void bit_xof128_zeroize(bit_xof128_state *st)
{
    bit_zeroize(st, sizeof(*st));
}
#else
void bit_xof256_init_dom(bit_xof256_state *st, uint8_t dom_id, const uint8_t *seed,
                         size_t seedlen, uint16_t nonce)
{
#if BIT_USE_SHAKE
    uint8_t extseed[BIT_DOMAIN_BYTES + BIT_MASK_SEEDBYTES + sizeof(uint16_t)];
    bit_write_domain(extseed, dom_id);
    memcpy(extseed + BIT_DOMAIN_BYTES, seed, seedlen);
    store16_le(extseed + BIT_DOMAIN_BYTES + seedlen, nonce);
    shake256_absorb(&st->state, extseed, BIT_DOMAIN_BYTES + seedlen + sizeof(uint16_t));
    bit_zeroize(extseed, sizeof(extseed));
#else
    st->seed = seed;
    st->seed_len_bytes = seedlen;
    st->block = 0;
    st->dom_id = dom_id;
#endif
    st->leftover_len = 0;
    st->leftover_pos = 0;
    st->nonce = nonce;
}

static int bit_xof256_stream_blocks(bit_xof256_state *st, uint8_t *out, size_t nblocks)
{
#if BIT_USE_SHAKE
    shake256_squeezeblocks(out, nblocks, &st->state);
#else
    while (nblocks-- != 0) {
        uint8_t extseed[BIT_DOMAIN_BYTES + BIT_MASK_SEEDBYTES + 2 + 4];
        size_t off = BIT_DOMAIN_BYTES;
        bit_write_domain(extseed, st->dom_id);
        memcpy(extseed + off, st->seed, st->seed_len_bytes);
        off += st->seed_len_bytes;
        store16_le(extseed + off, st->nonce);
        off += 2;
        store32_be(extseed + off, st->block);
        off += 4;
        st->block++;
        int status = bit_xof256(out, BIT_XOF256_STREAM_BLOCKBYTES, extseed, off);
        bit_zeroize(extseed, sizeof(extseed));
        if (status != 0)
            return -1;
        out += BIT_XOF256_STREAM_BLOCKBYTES;
    }
#endif
    return 0;
}

static inline size_t xof_drain_leftover(uint8_t **out, size_t outlen, const uint8_t *leftover,
                                      size_t leftover_len, size_t *leftover_pos)
{
    if (*leftover_pos < leftover_len) {
        size_t available = leftover_len - *leftover_pos;
        size_t take = outlen < available ? outlen : available;
        memcpy(*out, leftover + *leftover_pos, take);
        *leftover_pos += take;
        *out += take;
        outlen -= take;
    }
    return outlen;
}

static inline void xof_finish_read(uint8_t *out, size_t tail_len, const uint8_t *leftover,
                                  size_t rate, size_t *leftover_len, size_t *leftover_pos)
{
    if (tail_len != 0) {
        memcpy(out, leftover, tail_len);
        *leftover_pos = tail_len;
        *leftover_len = rate;
    } else if (*leftover_pos == *leftover_len) {
        *leftover_pos = 0;
        *leftover_len = 0;
    }
}

int bit_xof256_squeeze(bit_xof256_state *st, uint8_t *out, size_t outlen)
{
    outlen = xof_drain_leftover(&out, outlen, st->leftover, st->leftover_len,
                                &st->leftover_pos);

    if (outlen >= BIT_XOF256_STREAM_BLOCKBYTES) {
        size_t nblocks = outlen / BIT_XOF256_STREAM_BLOCKBYTES;
        size_t nbytes = nblocks * BIT_XOF256_STREAM_BLOCKBYTES;
        if (bit_xof256_stream_blocks(st, out, nblocks) != 0)
            return -1;
        out += nbytes;
        outlen -= nbytes;
    }

    if (outlen != 0 && bit_xof256_stream_blocks(st, st->leftover, 1) != 0)
        return -1;
    xof_finish_read(out, outlen, st->leftover, BIT_XOF256_STREAM_BLOCKBYTES,
                     &st->leftover_len, &st->leftover_pos);
    return 0;
}

void bit_xof256_zeroize(bit_xof256_state *st)
{
#if BIT_USE_SHAKE
    bit_zeroize(st->state.ctx, PQC_SHAKECTX_BYTES);
    shake256_ctx_release(&st->state);
#else
    st->seed = NULL;
    st->seed_len_bytes = 0;
    st->block = 0;
    st->dom_id = 0;
#endif
    bit_zeroize(st->leftover, sizeof(st->leftover));
    st->leftover_len = 0;
    st->leftover_pos = 0;
    st->nonce = 0;
}

void bit_xof256_ctx_init_dom(bit_xof256_ctx *ctx, uint8_t dom_id, const uint8_t *seed,
                             size_t seedlen)
{
#if BIT_USE_SHAKE
    uint8_t extseed[BIT_DOMAIN_BYTES + BIT_MASK_SEEDBYTES];
    bit_write_domain(extseed, dom_id);
    memcpy(extseed + BIT_DOMAIN_BYTES, seed, seedlen);
    shake256_absorb(&ctx->state, extseed, BIT_DOMAIN_BYTES + seedlen);
    bit_zeroize(extseed, sizeof(extseed));
#else
    ctx->seed = seed;
    ctx->seed_len_bytes = seedlen;
    ctx->block = 0;
    ctx->dom_id = dom_id;
#endif
}

int bit_xof256_ctx_squeezeblocks(bit_xof256_ctx *ctx, uint8_t *out, size_t nblocks)
{
#if BIT_USE_SHAKE
    shake256_squeezeblocks(out, nblocks, &ctx->state);
#else
    for (size_t i = 0; i < nblocks; i++) {
        uint8_t extseed[BIT_DOMAIN_BYTES + BIT_MASK_SEEDBYTES + 4];
        size_t off = BIT_DOMAIN_BYTES;
        bit_write_domain(extseed, ctx->dom_id);
        memcpy(extseed + off, ctx->seed, ctx->seed_len_bytes);
        off += ctx->seed_len_bytes;
        store32_be(extseed + off, ctx->block);
        off += 4;
        ctx->block++;
        int status = bit_xof256(out + i * BIT_XOF256_RATE, BIT_XOF256_RATE, extseed, off);
        bit_zeroize(extseed, sizeof(extseed));
        if (status != 0)
            return -1;
    }
#endif
    return 0;
}

void bit_xof256_ctx_zeroize(bit_xof256_ctx *ctx)
{
#if BIT_USE_SHAKE
    bit_zeroize(ctx->state.ctx, PQC_SHAKECTX_BYTES);
    shake256_ctx_release(&ctx->state);
#else
    ctx->seed = NULL;
    ctx->seed_len_bytes = 0;
    ctx->block = 0;
    ctx->dom_id = 0;
#endif
}

void bit_xof128_init(bit_xof128_state *st, const uint8_t *in, size_t inlen)
{
#if BIT_USE_SHAKE
    shake128_absorb(&st->state, in, inlen);
    st->leftover_len = 0;
    st->leftover_pos = 0;
#else
    st->seed = in;
    st->seed_len_bytes = inlen;
    st->block = 0;
#endif
}

int bit_xof128_squeeze(bit_xof128_state *st, uint8_t *out, size_t outlen)
{
#if BIT_USE_SHAKE
    outlen = xof_drain_leftover(&out, outlen, st->leftover, st->leftover_len,
                                &st->leftover_pos);

    size_t nblocks = outlen / SHAKE128_RATE;
    if (nblocks != 0) {
        shake128_squeezeblocks(out, nblocks, &st->state);
        out += nblocks * SHAKE128_RATE;
        outlen -= nblocks * SHAKE128_RATE;
    }

    if (outlen != 0)
        shake128_squeezeblocks(st->leftover, 1, &st->state);
    xof_finish_read(out, outlen, st->leftover, SHAKE128_RATE, &st->leftover_len,
                     &st->leftover_pos);
    return 0;
#else
    /* Fixed-size stack buffer (zero VLA under -Wvla). */
    uint8_t extseed[BIT_DOMAIN_BYTES + BIT_MASK_SEEDBYTES + 8];
    if (st->seed_len_bytes + 4U > sizeof(extseed))
        return -1;
    memcpy(extseed, st->seed, st->seed_len_bytes);
    store32_be(extseed + st->seed_len_bytes, st->block);
    st->block++;
    int status = bit_xof256(out, outlen, extseed, st->seed_len_bytes + 4U);
    bit_zeroize(extseed, sizeof(extseed));
    return status;
#endif
}

void bit_xof128_zeroize(bit_xof128_state *st)
{
#if BIT_USE_SHAKE
    bit_zeroize(st->state.ctx, PQC_SHAKECTX_BYTES);
    bit_zeroize(st->leftover, sizeof(st->leftover));
    st->leftover_len = 0;
    st->leftover_pos = 0;
    shake128_ctx_release(&st->state);
#else
    st->seed = NULL;
    st->seed_len_bytes = 0;
    st->block = 0;
#endif
}
#endif /* BIT_DIRECT_OP_SHAKE */

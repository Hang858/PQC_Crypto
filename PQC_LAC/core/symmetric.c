#include "symmetric.h"
#include <limits.h>
#include <string.h>

#if !BIT_USE_SHAKE
static void store_be32(uint8_t *p, uint32_t x)
{
    p[0] = x >> 24;
    p[1] = x >> 16;
    p[2] = x >> 8;
    p[3] = x;
}
#endif

int bit_xof(unsigned long long out_bits, const uint8_t *msg,
            unsigned long long in_bits, uint8_t *out)
{
    if (!msg || !out || ((out_bits | in_bits) & 7) ||
        out_bits / 8 > INT_MAX || in_bits / 8 > INT_MAX) return -1;
    int len = (int)(out_bits / 8);
#if BIT_USE_SHAKE
    return OP_hash(OP_ALG_SHAKE256, OP_MODE_NORMAL, len, msg, in_bits / 8, 0, out);
#else
    // NGCC pseudoXOF = SM3(msg || BE32(1)) || SM3(msg || BE32(2)) ...
    // Clone the absorbed prefix so long public keys are read only once.
    uint64_t prefix[OP_STATE_SIZE_SM3 / 8] = {0};
    if (OP_hash_init(OP_ALG_SM3, prefix, sizeof prefix) ||
        OP_hash_absorb(OP_ALG_SM3, prefix, sizeof prefix, msg, in_bits / 8)) return -1;
    for (uint32_t i = 1; len > 0; ++i) {
        uint64_t ctx[OP_STATE_SIZE_SM3 / 8];
        uint8_t counter[4], digest[32];
        memcpy(ctx, prefix, sizeof ctx);
        store_be32(counter, i);
        if (OP_hash_absorb(OP_ALG_SM3, ctx, sizeof ctx, counter, 4) ||
            OP_hash_squeeze(OP_ALG_SM3, ctx, sizeof ctx, digest, 32)) return -1;
        int take = len < 32 ? len : 32;
        memcpy(out, digest, take);
        out += take;
        len -= take;
    }
    return 0;
#endif
}

void bit_xof128_stream_init(xof128_stream *s, const uint8_t *seed, size_t len, uint8_t nonce)
{
#if BIT_USE_SHAKE
    s->status = len > INT_MAX ||
        OP_hash_init(OP_ALG_SHAKE128, s->state, sizeof s->state) ||
        OP_hash_absorb(OP_ALG_SHAKE128, s->state, sizeof s->state, seed, len) ||
        OP_hash_absorb(OP_ALG_SHAKE128, s->state, sizeof s->state, &nonce, 1);
#else
    s->used = 0;
    if (len > sizeof s->input - 5) return;
    memcpy(s->input, seed, len);
    s->input[len] = nonce;
    s->used = len + 5;
    s->block = 0;
#endif
}

int bit_xof128_stream_squeeze(xof128_stream *s, uint8_t *out, size_t len)
{
#if BIT_USE_SHAKE
    if (s->status || len > INT_MAX) return -1;
    return OP_hash_squeeze(OP_ALG_SHAKE128, s->state, sizeof s->state, out, len);
#else
    if (!s->used || len > INT_MAX) return -1;
    store_be32(s->input + s->used - 4, s->block++);
    return bit_xof(8ULL * len, s->input, 8ULL * s->used, out);
#endif
}

void bit_xof128_stream_release(xof128_stream *s)
{
    memset(s, 0, sizeof *s);
}

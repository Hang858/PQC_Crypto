#include "sha3_interface.h"

/* SHAKE-only backend. There is one physical sponge, shared by all calls. */
_Static_assert(sizeof(sha3_ctx_t) <= OP_STATE_SIZE_SHA3, "SHAKE state too small");

static int supported(uint8_t alg)
{
    return alg == OP_ALG_SHAKE128 || alg == OP_ALG_SHAKE256;
}

int32_t OP_hash_init(uint8_t alg, void *s, int32_t size)
{
    if (!supported(alg) || !s || size < OP_STATE_SIZE_SHA3) return OP_FAILURE;
    return sha3_init(alg, s, size) == SHA3_OK ? OP_SUCCESS : OP_FAILURE;
}

int32_t OP_hash_absorb(uint8_t alg, void *s, int32_t size, const void *in, int32_t len)
{
    if (!supported(alg) || !s || size < OP_STATE_SIZE_SHA3 || len < 0 ||
        ((sha3_ctx_t *)s)->IS_FINALIZED) return OP_FAILURE;
    if (!len) return OP_SUCCESS;
    return sha3_absorb(alg, s, size, in, len) == SHA3_OK ? OP_SUCCESS : OP_FAILURE;
}

int32_t OP_hash_squeeze(uint8_t alg, void *s, int32_t size, void *out, int32_t len)
{
    if (!supported(alg) || !s || size < OP_STATE_SIZE_SHA3 || len < 0) return OP_FAILURE;
    if (!len) return OP_SUCCESS;
    return sha3_squeeze(alg, s, size, out, len) == SHA3_OK ? OP_SUCCESS : OP_FAILURE;
}

int32_t OP_hash(uint8_t alg, uint8_t mode, int32_t n, const void *in,
                int32_t len, uint8_t links, void *out)
{
    if (!supported(alg) || mode != OP_MODE_NORMAL || links || n <= 0 || len < 0)
        return OP_FAILURE;
    if (!len) {
        uint64_t s[OP_STATE_SIZE_SHA3 / 8];
        if (OP_hash_init(alg, s, sizeof s)) return OP_FAILURE;
        return OP_hash_squeeze(alg, s, sizeof s, out, n);
    }
    return sha3_hash(alg, (uint8_t *)in, len, out, n) == SHA3_OK ? OP_SUCCESS : OP_FAILURE;
}

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "operator_interface.h"

#ifndef SHA3_HARDWARE_IMPL
#include "sm3.h"
#include "sha256.h"
#include "sha3.h"

/*
 * Test mode for hash accelerators whose state argument is only an API
 * placeholder.  Such accelerators keep the live SHA-3/SHAKE state inside the
 * device, so passing a previously saved buffer cannot restore an old stream.
 */
#ifdef OP_HASH_OPAQUE_STATE_TEST
static uint64_t g_opaque_sha3_state[OP_STATE_SIZE_SHA3 / sizeof(uint64_t)];

static void *op_hash_live_state(uint8_t alg, void *state)
{
    switch (alg) {
    case OP_ALG_SHAKE128:
    case OP_ALG_SHAKE256:
    case OP_ALG_SHA3_256:
    case OP_ALG_SHA3_384:
    case OP_ALG_SHA3_512:
        return g_opaque_sha3_state;
    default:
        return state;
    }
}
#else
static void *op_hash_live_state(uint8_t alg, void *state)
{
    (void)alg;
    return state;
}
#endif

int OP_hash_init(uint8_t alg, void *s, int s_len) {
    s = op_hash_live_state(alg, s);
    switch (alg)
    {
    case OP_ALG_SHA256:
        if ((size_t)s_len < sizeof(SHA256_CTX)) {
            return OP_FAILURE;
        }
        SHA256_Init((SHA256_CTX *)s);
        return OP_SUCCESS;
    case OP_ALG_SM3:
        if ((size_t)s_len < sizeof(SM3_STATE)) {
            return OP_FAILURE;
        }
        SM3_init((SM3_STATE*)s);
        return OP_SUCCESS;
    case OP_ALG_SHAKE128:
    case OP_ALG_SHAKE256:
    case OP_ALG_SHA3_256:
    case OP_ALG_SHA3_384:
    case OP_ALG_SHA3_512:
        if (s_len < OP_STATE_SIZE_SHA3) {
            return OP_FAILURE;
        }
        memset(s, 0, s_len);
        break;
    default:
        return OP_FAILURE;
    }
    return 0;
}

int OP_hash_absorb(uint8_t alg, void *s, int s_len, const void *input, int input_len) {
    s = op_hash_live_state(alg, s);
    (void)s_len;
    if (alg == OP_ALG_SHA256) {
        SHA256_CTX *state = (SHA256_CTX *)s;
        SHA256_Update(state, input, input_len);
        return 0;
    } else if (alg == OP_ALG_SM3) {
        SM3_STATE *state = (SM3_STATE *)s;
        SM3_process(state, (unsigned char *)input, input_len);
        return 0;
    } else {
        uint64_t *state = (uint64_t *)s;
        unsigned int rate;
        uint8_t padding;

        if (get_alg_params(alg, &rate, &padding) != 0) return -1;

        unsigned int pos = GET_POS(state);
        pos = oph_absorb(state, pos, rate, (const uint8_t*)input, input_len);
        SET_POS(state, pos);
        return 0;
    }
}

int OP_hash_squeeze(uint8_t alg, void *s, int s_len, void *output, int output_len) {
    s = op_hash_live_state(alg, s);
    (void)s_len;
    if (alg == OP_ALG_SHA256) {
        SHA256_CTX *state = (SHA256_CTX *)s;
        SHA256_Final((unsigned char *)output, state);
        return 0;
    } else if (alg == OP_ALG_SM3) {
        SM3_STATE *state = (SM3_STATE *)s;
        SM3_done(state, (unsigned char *)output);
        return 0;
    } else {
        uint64_t *state = (uint64_t *)s;
        uint8_t *out = (uint8_t *)output;

        unsigned int rate;
        uint8_t padding;

        if (get_alg_params(alg, &rate, &padding) != 0) return -1;

        unsigned int pos = GET_POS(state);
        if (!IS_FINALIZED(state)) {
            ((uint8_t *)state)[pos] ^= padding;
            ((uint8_t *)state)[rate - 1] ^= 0x80;

            oph_permute(state);

            pos = 0;
            SET_FINALIZED(state);
        }
        pos = oph_squeeze(out, output_len, state, pos, rate);
        SET_POS(state, pos);
        return 0;
    }
}

/**
 * @brief OP_hash 软件参考
 *
 */
int OP_hash(uint8_t alg, void *output, int n, const void *input, int input_len) {
    // 基础参数检查
    if ((input == NULL && input_len != 0) || output == NULL || input_len < 0 || n <= 0) {
        return OP_FAILURE;
    }
    if (alg == OP_ALG_SHA256) {
        // 调用 SHA-256 实现
        if (n != 32) {
            return OP_FAILURE; // SHA-256 输出长度固定为32字节
        }
        SHA256_CTX ctx;
        SHA256_Init(&ctx);
        SHA256_Update(&ctx, input, input_len);
        SHA256_Final(output, &ctx);
        return OP_SUCCESS;
    } else if (alg == OP_ALG_SM3) {
        // 调用 SM3 实现
        if (n != 32) {
            return OP_FAILURE; // SM3 输出长度固定为32字节
        }
        SM3_256((unsigned char *)input, input_len, (unsigned char *)output);
        return OP_SUCCESS;
    }

    uint64_t s[25];
    uint8_t *out_ptr = (uint8_t *)output;
    const uint8_t *in_ptr = (const uint8_t *)input;
    unsigned int rate;
    uint8_t padding;

    // 1. 根据算法选择参数
    switch (alg) {
        case OP_ALG_SHAKE128:
            rate = OPH_SHAKE128_RATE;
            padding = 0x1F;
            break;
        case OP_ALG_SHAKE256:
            rate = OPH_SHAKE256_RATE;
            padding = 0x1F;
            break;
        case OP_ALG_SHA3_256:
            if (n != 32) return -1;
            rate = OPH_SHA3_256_RATE;
            padding = 0x06;
            break;
        case OP_ALG_SHA3_384:
            if (n != 48) return -1;
            rate = OPH_SHA3_384_RATE;
            padding = 0x06;
            break;
        case OP_ALG_SHA3_512:
            if (n != 64) return -1;
            rate = OPH_SHA3_512_RATE;
            padding = 0x06;
            break;
        default:
            return -1; // 不支持的算法
    }

    // 2. 核心逻辑执行

    if (alg == OP_ALG_SHA3_256 || alg == OP_ALG_SHA3_512 || alg == OP_ALG_SHA3_384) {
        oph_absorb_once(s, rate, in_ptr, (size_t)input_len, padding);
        oph_permute(s);

        unsigned int i;
        for (i = 0; i < (unsigned int)n / 8; i++) {
            oph_store64(out_ptr + 8 * i, s[i]);
        }
        return 0;
    }

    oph_init(s);
    unsigned int pos = 0;
    pos = oph_absorb(s, pos, rate, in_ptr, (size_t)input_len);
    oph_finalize(s, pos, rate, padding);

    pos = rate;
    oph_squeeze(out_ptr, (size_t)n, s, pos, rate);

    return 0;
}

static uint64_t g_soft_xof_state[OP_STATE_SIZE_SHA3 / sizeof(uint64_t)];
static uint8_t  g_soft_xof_alg = 0U;

int OP_xof_start(uint8_t alg, const void *prefix, uint32_t prefix_len,
                 uint32_t tail, uint32_t tail_len)
{
    uint8_t tail_buf[4];
    if (alg != OP_ALG_SHAKE128 && alg != OP_ALG_SHAKE256) {
        return OP_FAILURE;
    }
    if ((prefix == NULL && prefix_len != 0U) || tail_len > 3U) {
        return OP_FAILURE;
    }
    if (OP_hash_init(alg, g_soft_xof_state, (int)sizeof(g_soft_xof_state)) != OP_SUCCESS) {
        return OP_FAILURE;
    }
    if (prefix_len != 0U &&
        OP_hash_absorb(alg, g_soft_xof_state, (int)sizeof(g_soft_xof_state),
                       prefix, (int)prefix_len) != OP_SUCCESS) {
        return OP_FAILURE;
    }
    if (tail_len != 0U) {
        for (uint32_t i = 0U; i < tail_len; ++i) {
            tail_buf[i] = (uint8_t)(tail >> (8U * i));
        }
        if (OP_hash_absorb(alg, g_soft_xof_state, (int)sizeof(g_soft_xof_state),
                           tail_buf, (int)tail_len) != OP_SUCCESS) {
            return OP_FAILURE;
        }
    }
    g_soft_xof_alg = alg;
    return OP_SUCCESS;
}

int OP_xof_squeeze(void *out, uint32_t out_bytes, int async_next)
{
    (void)async_next;
    if (g_soft_xof_alg == 0U) {
        return OP_FAILURE;
    }
    if (out_bytes == 0U) {
        return OP_SUCCESS;
    }
    return OP_hash_squeeze(g_soft_xof_alg, g_soft_xof_state,
                           (int)sizeof(g_soft_xof_state), out, (int)out_bytes);
}

#else
typedef int op_hash_hw_unused_t;
#endif

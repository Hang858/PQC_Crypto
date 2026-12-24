#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
#include <stdint.h>
#include <string.h>

#include "sha3.h"
#include "sha3_interface.h"

void sha3_set_hw_config(uint8_t is_little_endian, uint8_t use_dma, uint8_t use_soft_padding)
{
    uint32_t reg_val = sha3_reg_read(SCCFG_OFFSET);

    reg_val &= ~(SCCFG_BYTE_LITEND | SCCFG_DMA_EN | SCCFG_SOFT_PADDING);

    if (is_little_endian)
        reg_val |= SCCFG_BYTE_LITEND;
    if (use_dma)
        reg_val |= SCCFG_DMA_EN;
    if (use_soft_padding)
        reg_val |= SCCFG_SOFT_PADDING;

    sha3_reg_write(SCCFG_OFFSET, reg_val);
}

uint32_t sha3_get_algorithm_params(uint8_t alg, sha3_alg_params_t *params)
{
    if (params == NULL) {
        return SHA3_ERR_NULL_PTR;
    }

    switch (alg) {
        case OP_ALG_SHA3_224:
            params->block_size  = SHA3_BLOCK_SIZE_224;
            params->padding     = 0x06;
            params->output_size = SHA3_HASH_SIZE_224;
            params->scmr_val    = SCMR_SHA3_224;
            break;
        case OP_ALG_SHA3_256:
            params->block_size  = SHA3_BLOCK_SIZE_256;
            params->padding     = 0x06;
            params->output_size = SHA3_HASH_SIZE_256;
            params->scmr_val    = SCMR_SHA3_256;
            break;
        case OP_ALG_SHA3_384:
            params->block_size  = SHA3_BLOCK_SIZE_384;
            params->padding     = 0x06;
            params->output_size = SHA3_HASH_SIZE_384;
            params->scmr_val    = SCMR_SHA3_384;
            break;
        case OP_ALG_SHA3_512:
            params->block_size  = SHA3_BLOCK_SIZE_512;
            params->padding     = 0x06;
            params->output_size = SHA3_HASH_SIZE_512;
            params->scmr_val    = SCMR_SHA3_512;
            break;
        case OP_ALG_SHAKE128:
            params->block_size  = SHA3_BLOCK_SIZE_SHAKE128;
            params->padding     = 0x1F;
            params->output_size = SHA3_HASH_SIZE_SHAKE128;
            params->scmr_val    = SCMR_SHAKE128;
            break;
        case OP_ALG_SHAKE256:
            params->block_size  = SHA3_BLOCK_SIZE_SHAKE256;
            params->padding     = 0x1F;
            params->output_size = SHA3_HASH_SIZE_SHAKE256;
            params->scmr_val    = SCMR_SHAKE256;
            break;
        default:
            return SHA3_ERR_ARG;
    }

    return SHA3_OK;
}

/* [核验说明] 严格别名安全的 4 字节对齐与非对齐小端 32 位读写，避免直接指针强转。 */
static inline uint32_t sha3_load32_aligned(const uint8_t *p)
{
    uint32_t w;
#if defined(__GNUC__) || defined(__clang__)
    memcpy(&w, __builtin_assume_aligned(p, 4), sizeof(w));
#else
    memcpy(&w, p, sizeof(w));
#endif
    return w;
}

static inline uint32_t sha3_load32_unaligned(const uint8_t *p)
{
    uint32_t w;
    memcpy(&w, p, sizeof(w));
    return w;
}

static inline void sha3_store32_aligned(uint8_t *p, uint32_t w)
{
#if defined(__GNUC__) || defined(__clang__)
    memcpy(__builtin_assume_aligned(p, 4), &w, sizeof(w));
#else
    memcpy(p, &w, sizeof(w));
#endif
}

static inline void sha3_store32_unaligned(uint8_t *p, uint32_t w)
{
    memcpy(p, &w, sizeof(w));
}

static inline void sha3_fast_copy(uint8_t *dst, const uint8_t *src, uint32_t len)
{
    if ((((uintptr_t)dst | (uintptr_t)src) & 3U) == 0U) {
        while (len >= 16U) {
            uint32_t a = sha3_load32_aligned(src + 0U);
            uint32_t b = sha3_load32_aligned(src + 4U);
            uint32_t c = sha3_load32_aligned(src + 8U);
            uint32_t d = sha3_load32_aligned(src + 12U);
            sha3_store32_aligned(dst + 0U, a);
            sha3_store32_aligned(dst + 4U, b);
            sha3_store32_aligned(dst + 8U, c);
            sha3_store32_aligned(dst + 12U, d);
            dst += 16U;
            src += 16U;
            len -= 16U;
        }
        while (len >= 4U) {
            sha3_store32_aligned(dst, sha3_load32_aligned(src));
            dst += 4U;
            src += 4U;
            len -= 4U;
        }
    }
    while (len != 0U) {
        *dst++ = *src++;
        --len;
    }
}

static inline void sha3_write_words_scdr(volatile uint32_t *scdr, const uint8_t *inb, uint32_t words)
{
    uint32_t i = 0;
    if ((((uintptr_t)inb & 3U) == 0U)) {
        for (; i + 4U <= words; i += 4U, inb += 16U) {
            uint32_t w0 = sha3_load32_aligned(inb + 0U);
            uint32_t w1 = sha3_load32_aligned(inb + 4U);
            uint32_t w2 = sha3_load32_aligned(inb + 8U);
            uint32_t w3 = sha3_load32_aligned(inb + 12U);
            SCDR_WRITE(scdr, w0);
            SCDR_WRITE(scdr, w1);
            SCDR_WRITE(scdr, w2);
            SCDR_WRITE(scdr, w3);
        }
        for (; i < words; ++i, inb += 4U) {
            SCDR_WRITE(scdr, sha3_load32_aligned(inb));
        }
    } else {
        for (; i < words; ++i, inb += 4U) {
            SCDR_WRITE(scdr, sha3_load32_unaligned(inb));
        }
    }
}

static inline void sha3_read_words_scdr(volatile uint32_t *scdr, uint8_t *outb, uint32_t words)
{
    uint32_t i = 0;
    if ((((uintptr_t)outb & 3U) == 0U)) {
        for (; i + 4U <= words; i += 4U, outb += 16U) {
            uint32_t w0 = SCDR_READ(scdr);
            uint32_t w1 = SCDR_READ(scdr);
            uint32_t w2 = SCDR_READ(scdr);
            uint32_t w3 = SCDR_READ(scdr);
            sha3_store32_aligned(outb + 0U, w0);
            sha3_store32_aligned(outb + 4U, w1);
            sha3_store32_aligned(outb + 8U, w2);
            sha3_store32_aligned(outb + 12U, w3);
        }
        for (; i < words; ++i, outb += 4U) {
            sha3_store32_aligned(outb, SCDR_READ(scdr));
        }
    } else {
        for (; i < words; ++i, outb += 4U) {
            sha3_store32_unaligned(outb, SCDR_READ(scdr));
        }
    }
}

/* [核验说明] 复位 SHA3 硬件并配置为小端、CPU 模式、硬件填充（与 TS300V 实板验证驱动一致）。 */
static int wait_status(uint32_t reg, uint32_t mask, uint32_t expected)
{
    for (unsigned i = 0; i < 2000000; ++i)
        if (((uint32_t)sha3_reg_read(reg) & mask) == expected) return 0;
    return -1;
}

static inline int sha3_hw_reset_config(uint32_t scmr_val)
{
    sha3_reg_write(SCSR_OFFSET, 0U);
    if (wait_status(SCSR_OFFSET, UINT32_MAX, 0)) return -1;
    sha3_reg_write(SCCFG_OFFSET, SCCFG_SHA3_CLR);
    if (wait_status(SCCFG_OFFSET, UINT32_MAX, 0)) return -1;

    sha3_reg_write(SCMR_OFFSET, SCMR_NO_CHAIN | scmr_val);
    sha3_reg_write(SCIER_OFFSET, 0U);
    sha3_reg_write(SCCFG_OFFSET, SCCFG_BYTE_LITEND);
    return 0;
}

void hw_sha3_absorb_block(void *input, uint32_t r)
{
    volatile uint32_t *scdr = (volatile uint32_t *)(uintptr_t)(SHA3CHAIN_BASE_ADDR + SCDR_OFFSET);
    sha3_reg_write(SCLEN_OFFSET, r);
    sha3_reg_write(SCCR_OFFSET, SCCR_AE);
    sha3_write_words_scdr(scdr, (const uint8_t *)input, r >> 2);
}

uint32_t sha3_init(uint8_t alg, void *s, uint32_t s_len)
{
    sha3_alg_params_t params;
    sha3_ctx_t *pCtx;
    if (sha3_get_algorithm_params(alg, &params) != SHA3_OK) return SHA3_ERR_ARG;
    if (s_len < sizeof(sha3_ctx_t)) return SHA3_ERR_INVALID_LEN;
    if (s == NULL) return SHA3_ERR_NULL_PTR;

    pCtx = (sha3_ctx_t *)s;
    pCtx->pos = 0U;
    pCtx->IS_FINALIZED = 0U;

    if (sha3_hw_reset_config(params.scmr_val)) return SHA3_ERR_SRDONE;
    return SHA3_OK;
}

uint32_t sha3_absorb(uint8_t alg, void *s, uint32_t s_len, const uint8_t *input, uint32_t input_len)
{
    const uint8_t *in = input;
    uint32_t remain = input_len;
    sha3_alg_params_t params;
    sha3_ctx_t *pCtx = (sha3_ctx_t *)s;
    uint8_t r;

    if (sha3_get_algorithm_params(alg, &params) != SHA3_OK) return SHA3_ERR_ARG;
    if (input == NULL || s == NULL) return SHA3_ERR_NULL_PTR;
    if (input_len == 0U || s_len < sizeof(sha3_ctx_t)) return SHA3_ERR_INVALID_LEN;

    r = params.block_size;
    while (remain > 0U) {
        if (pCtx->pos == 0U && remain >= r && (((uintptr_t)in & 3U) == 0U)) {
            hw_sha3_absorb_block((void *)in, r);
            if (wait_status(SCSR_OFFSET, SCSR_LOOP_DONE, SCSR_LOOP_DONE)) return SHA3_ERR_SRDONE;
            sha3_reg_write(SCSR_OFFSET, 0U);
            in += r;
            remain -= r;
            continue;
        }
        uint8_t can_copy = (uint8_t)(r - pCtx->pos);
        if (can_copy > remain) {
            can_copy = (uint8_t)remain;
        }
        sha3_fast_copy(&pCtx->buf[pCtx->pos], in, can_copy);
        in += can_copy;
        pCtx->pos = (uint8_t)(pCtx->pos + can_copy);
        remain -= can_copy;

        if (pCtx->pos == r) {
            hw_sha3_absorb_block(pCtx->buf, r);
            if (wait_status(SCSR_OFFSET, SCSR_LOOP_DONE, SCSR_LOOP_DONE)) return SHA3_ERR_SRDONE;
            sha3_reg_write(SCSR_OFFSET, 0U);
            pCtx->pos = 0U;
        }
    }

    return SHA3_OK;
}

uint32_t sha3_squeeze(uint8_t alg, void *s, uint32_t s_len, uint8_t *output, uint32_t output_len)
{
    sha3_alg_params_t params;
    uint8_t block_size;
    sha3_ctx_t *pCtx;
    uint8_t firstSqueeze = 0U;
    volatile uint32_t *scdr = (volatile uint32_t *)(uintptr_t)(SHA3CHAIN_BASE_ADDR + SCDR_OFFSET);

    if (sha3_get_algorithm_params(alg, &params) != SHA3_OK) return SHA3_ERR_ARG;
    if (output == NULL || s == NULL) return SHA3_ERR_NULL_PTR;
    if (output_len == 0U || s_len < sizeof(sha3_ctx_t)) return SHA3_ERR_INVALID_LEN;

    block_size = params.block_size;
    pCtx = (sha3_ctx_t *)s;

    if (0x5aU != pCtx->IS_FINALIZED) {
        uint32_t words = pCtx->pos >> 2;
        uint32_t rem = pCtx->pos & 3U;
        sha3_reg_write(SCLEN_OFFSET, pCtx->pos);
        sha3_reg_write(SCCR_OFFSET, SCCR_AE);
        sha3_write_words_scdr(scdr, pCtx->buf, words);
        if (rem != 0U) {
            uint32_t last = 0U;
            for (uint32_t i = 0; i < rem; ++i) {
                last |= (uint32_t)pCtx->buf[(words << 2) + i] << (8U * i);
            }
            SCDR_WRITE(scdr, last);
        }
        if (wait_status(SCSR_OFFSET, SCSR_DONE, SCSR_DONE)) return SHA3_ERR_SRDONE;
        pCtx->pos = block_size;
        pCtx->IS_FINALIZED = 0x5aU;
        firstSqueeze = 0x5aU;
    }

    while (output_len > 0U) {
        if (pCtx->pos < block_size) {
            uint32_t avail = (uint32_t)(block_size - pCtx->pos);
            uint32_t take = (avail < output_len) ? avail : output_len;
            sha3_fast_copy(output, pCtx->buf + pCtx->pos, take);
            pCtx->pos = (uint8_t)(pCtx->pos + take);
            output += take;
            output_len -= take;
            continue;
        }
        if (0x5aU != firstSqueeze) {
            sha3_reg_write(SCSR_OFFSET, 0U);
            sha3_reg_write(SCCR_OFFSET, SCCR_AE_SHAKE);
            if (wait_status(SCSR_OFFSET, SCSR_DONE, SCSR_DONE)) return SHA3_ERR_SRDONE;
        }
        firstSqueeze = 0U;
        if (output_len >= block_size && (((uintptr_t)output & 3U) == 0U)) {
            sha3_read_words_scdr(scdr, output, block_size >> 2);
            output += block_size;
            output_len -= block_size;
        } else {
            sha3_read_words_scdr(scdr, pCtx->buf, block_size >> 2);
            pCtx->pos = 0U;
        }
    }

    return SHA3_OK;
}

uint32_t sha3_hash(uint8_t alg, uint8_t *input, uint32_t input_len, uint8_t *output, uint32_t output_len)
{
    sha3_alg_params_t params;
    const uint8_t *in_ptr = input;
    uint8_t *out_ptr = output;
    uint32_t remain_len = input_len;
    uint32_t out_remain = output_len;
    uint32_t flag = 0U;
    volatile uint32_t *scdr = (volatile uint32_t *)(uintptr_t)(SHA3CHAIN_BASE_ADDR + SCDR_OFFSET);

    if (input == NULL || output == NULL) return SHA3_ERR_NULL_PTR;
    if (input_len == 0U || output_len == 0U) return SHA3_ERR_INVALID_LEN;
    if (sha3_get_algorithm_params(alg, &params) != SHA3_OK) return SHA3_ERR_ARG;

    if (sha3_hw_reset_config(params.scmr_val)) return SHA3_ERR_SRDONE;

    while (remain_len > 0U) {
        uint32_t curr_len = (remain_len > params.block_size) ? params.block_size : remain_len;
        uint32_t words = curr_len >> 2;
        uint32_t rem = curr_len & 3U;

        sha3_reg_write(SCLEN_OFFSET, curr_len);
        sha3_reg_write(SCCR_OFFSET, SCCR_AE);
        sha3_write_words_scdr(scdr, in_ptr, words);
        if (rem > 0U) {
            uint32_t last = 0U;
            uint32_t base_idx = words << 2;
            for (uint32_t i = 0; i < rem; ++i) {
                last |= (uint32_t)in_ptr[base_idx + i] << (8U * i);
            }
            SCDR_WRITE(scdr, last);
        }

        if (remain_len >= params.block_size) {
            if (wait_status(SCSR_OFFSET, SCSR_LOOP_DONE, SCSR_LOOP_DONE)) return SHA3_ERR_SRDONE;
            sha3_reg_write(SCSR_OFFSET, 0U);
            if (remain_len == params.block_size) {
                flag = 0x5aU;
            }
        }

        in_ptr += curr_len;
        remain_len -= curr_len;
    }

    if (flag != 0U) {
        sha3_reg_write(SCLEN_OFFSET, 0U);
        sha3_reg_write(SCCR_OFFSET, SCCR_AE);
    }

    if (wait_status(SCSR_OFFSET, SCSR_DONE, SCSR_DONE)) return SHA3_ERR_SRDONE;

    const uint32_t out_block_words = params.output_size >> 2;
    while (out_remain > 0U) {
        uint32_t take_bytes = (out_remain < params.output_size) ? out_remain : params.output_size;
        uint32_t take_words = take_bytes >> 2;
        uint32_t rem = take_bytes & 3U;
        uint32_t consumed = take_words;

        sha3_read_words_scdr(scdr, out_ptr, take_words);
        out_ptr += (take_words << 2);

        if (rem > 0U) {
            uint32_t w = SCDR_READ(scdr);
            for (uint32_t j = 0; j < rem; ++j) {
                out_ptr[j] = (uint8_t)(w >> (8U * j));
            }
            out_ptr += rem;
            ++consumed;
        }
        out_remain -= take_bytes;

        if (out_remain > 0U) {
            for (; consumed < out_block_words; ++consumed) {
                (void)SCDR_READ(scdr);
            }
            sha3_reg_write(SCSR_OFFSET, 0U);
            sha3_reg_write(SCCR_OFFSET, SCCR_AE_SHAKE);
            if (wait_status(SCSR_OFFSET, SCSR_DONE, SCSR_DONE)) return SHA3_ERR_SRDONE;
        }
    }

    sha3_reg_write(SCSR_OFFSET, 0U);
    sha3_reg_write(SCCFG_OFFSET, SCCFG_SHA3_CLR);
    return SHA3_OK;
}

/* ==========================================================================
 * TS300V 硬件 SHA3/SHAKE 通用驱动实现（算法无关）
 *
 * [驱动优化总览] 相对原版驱动的集中改进：
 *   1. 启用硬件自动补齐 (HW_PADDING)，省去短输入整块软件清零与域填充开销；
 *   2. 严格别名安全的 4 字节对齐字读写 + 4 字展开 SCDR FIFO 读写与内存拷贝；
 *   3. sha3_absorb / sha3_squeeze / sha3_hash 对齐零拷贝直写直读，绕过 200 B 缓冲往返；
 *   4. 统一短输入直通与同步/异步非阻塞 XOF 原语（sha3_xof_start / sha3_xof_squeeze），
 *      驱动内置速率与首块状态，支持与 CPU 或其他硬件算子并发重叠；
 *   5. 修正 sha3_squeeze 按 params.output_size 读取字数（修复 SHA3-512 读字数偏差）；
 *   6. 全路径有界超时轮询（SHA3_POLL_SPINS），超时直接返回 SHA3_ERR_SRDONE 防死锁。
 * ========================================================================== */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "sha3.h"
#include "sha3_interface.h"

void sha3_set_hw_config(uint8_t is_little_endian, uint8_t use_dma, uint8_t use_soft_padding)
{
    uint32_t reg_val = (uint32_t)sha3_reg_read(SCCFG_OFFSET);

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
            params->padding     = 0x06U;
            params->output_size = SHA3_HASH_SIZE_224;
            params->scmr_val    = SCMR_SHA3_224;
            break;
        case OP_ALG_SHA3_256:
            params->block_size  = SHA3_BLOCK_SIZE_256;
            params->padding     = 0x06U;
            params->output_size = SHA3_HASH_SIZE_256;
            params->scmr_val    = SCMR_SHA3_256;
            break;
        case OP_ALG_SHA3_384:
            params->block_size  = SHA3_BLOCK_SIZE_384;
            params->padding     = 0x06U;
            params->output_size = SHA3_HASH_SIZE_384;
            params->scmr_val    = SCMR_SHA3_384;
            break;
        case OP_ALG_SHA3_512:
            params->block_size  = SHA3_BLOCK_SIZE_512;
            params->padding     = 0x06U;
            params->output_size = SHA3_HASH_SIZE_512;
            params->scmr_val    = SCMR_SHA3_512;
            break;
        case OP_ALG_SHAKE128:
            params->block_size  = SHA3_BLOCK_SIZE_SHAKE128;
            params->padding     = 0x1FU;
            params->output_size = SHA3_HASH_SIZE_SHAKE128;
            params->scmr_val    = SCMR_SHAKE128;
            break;
        case OP_ALG_SHAKE256:
            params->block_size  = SHA3_BLOCK_SIZE_SHAKE256;
            params->padding     = 0x1FU;
            params->output_size = SHA3_HASH_SIZE_SHAKE256;
            params->scmr_val    = SCMR_SHAKE256;
            break;
        default:
            return SHA3_ERR_ARG;
    }

    return SHA3_OK;
}

/* --------------------------------------------------------------------------
 * [驱动优化 1] 严格别名安全的 32 位字读写、4 字展开拷贝与 SCDR FIFO 读写：
 *   - 4 字节对齐时通过 __builtin_assume_aligned 编译为单条 RV32 lw/sw；
 *   - 4 字展开（16 B/轮）减少循环分支开销并隐藏加载延迟，非对齐输入安全回退。
 * -------------------------------------------------------------------------- */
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
    uint32_t i = 0U;
    if ((((uintptr_t)inb & 3U) == 0U)) {
        for (; i + 4U <= words; i += 4U, inb += 16U) {
            uint32_t w0 = sha3_load32_aligned(inb + 0U);
            uint32_t w1 = sha3_load32_aligned(inb + 4U);
            uint32_t w2 = sha3_load32_aligned(inb + 8U);
            uint32_t w3 = sha3_load32_aligned(inb + 12U);
            *scdr = w0;
            *scdr = w1;
            *scdr = w2;
            *scdr = w3;
        }
        for (; i < words; ++i, inb += 4U) {
            *scdr = sha3_load32_aligned(inb);
        }
    } else {
        for (; i < words; ++i, inb += 4U) {
            *scdr = sha3_load32_unaligned(inb);
        }
    }
}

static inline void sha3_read_words_scdr(volatile uint32_t *scdr, uint8_t *outb, uint32_t words)
{
    uint32_t i = 0U;
    if ((((uintptr_t)outb & 3U) == 0U)) {
        for (; i + 4U <= words; i += 4U, outb += 16U) {
            uint32_t w0 = *scdr;
            uint32_t w1 = *scdr;
            uint32_t w2 = *scdr;
            uint32_t w3 = *scdr;
            sha3_store32_aligned(outb + 0U, w0);
            sha3_store32_aligned(outb + 4U, w1);
            sha3_store32_aligned(outb + 8U, w2);
            sha3_store32_aligned(outb + 12U, w3);
        }
        for (; i < words; ++i, outb += 4U) {
            sha3_store32_aligned(outb, *scdr);
        }
    } else {
        for (; i < words; ++i, outb += 4U) {
            sha3_store32_unaligned(outb, *scdr);
        }
    }
}

static inline void sha3_read_bytes_scdr(volatile uint32_t *scdr, uint8_t *outb, uint32_t take)
{
    uint32_t words = take >> 2;
    uint32_t rem = take & 3U;

    sha3_read_words_scdr(scdr, outb, words);
    if (rem != 0U) {
        uint32_t w = *scdr;
        outb += (words << 2);
        for (uint32_t j = 0U; j < rem; ++j) {
            outb[j] = (uint8_t)(w >> (8U * j));
        }
    }
}

/* --------------------------------------------------------------------------
 * [驱动优化 2] 有界超时轮询与 XOF 内部状态：
 *   - 防止硬件异常时无限自旋，超时直接返回失败；
 *   - g_xof_rate / g_xof_state（0=需触发续挤，1=当前块在途待 DONE）
 *     由驱动内部维护，省去调用方显式传递首块标志或算法标识。
 * -------------------------------------------------------------------------- */
#define SHA3_POLL_SPINS 2000000U
static uint8_t g_xof_rate  = 0U;
static uint8_t g_xof_state = 0U;

static inline int sha3_wait_zero(uint32_t offset)
{
    uint32_t spins = SHA3_POLL_SPINS;
    while (sha3_reg_read(offset) != 0) {
        if (--spins == 0U) {
            return 0;
        }
    }
    return 1;
}

static inline int sha3_wait_mask(uint32_t offset, uint32_t mask)
{
    uint32_t spins = SHA3_POLL_SPINS;
    while (((uint32_t)sha3_reg_read(offset) & mask) == 0U) {
        if (--spins == 0U) {
            return 0;
        }
    }
    return 1;
}

/* --------------------------------------------------------------------------
 * [驱动优化 3] 硬件自动补齐 (HW_PADDING) 与单次复位配置：
 *   直接写入 SCCFG = SCCFG_BYTE_LITEND（小端、CPU 模式、硬件补齐），
 *   避免读改写 SCCFG 与软件零填充。
 * -------------------------------------------------------------------------- */
static inline int sha3_hw_reset_config(uint32_t scmr_val)
{
    g_xof_state = 0U;
    sha3_reg_write(SCSR_OFFSET, 0U);
    if (!sha3_wait_zero(SCSR_OFFSET)) return 0;
    sha3_reg_write(SCCFG_OFFSET, SCCFG_SHA3_CLR);
    if (!sha3_wait_zero(SCCFG_OFFSET)) return 0;

    sha3_reg_write(SCMR_OFFSET, SCMR_NO_CHAIN | scmr_val);
    sha3_reg_write(SCIER_OFFSET, 0U);
    sha3_reg_write(SCCFG_OFFSET, SCCFG_BYTE_LITEND);
    return 1;
}

static inline void hw_sha3_absorb_block(const void *input, uint32_t r)
{
    volatile uint32_t *scdr = (volatile uint32_t *)(uintptr_t)(SHA3CHAIN_BASE_ADDR + SCDR_OFFSET);
    sha3_reg_write(SCLEN_OFFSET, r);
    sha3_reg_write(SCCR_OFFSET, SCCR_AE);
    sha3_write_words_scdr(scdr, (const uint8_t *)input, r >> 2);
}

/* --------------------------------------------------------------------------
 * [驱动优化 4] 统一短输入直通启动与同步/异步流水 XOF 挤出接口：
 *   绕过 sha3_ctx_t (200 B) 缓冲拷贝与重复参数查表，支持同步直挤与异步流水重叠。
 * -------------------------------------------------------------------------- */
uint32_t sha3_xof_start(uint8_t alg, const void *prefix, uint32_t prefix_len,
                        uint32_t tail_word, uint32_t tail_len)
{
    volatile uint32_t *scdr = (volatile uint32_t *)(uintptr_t)(SHA3CHAIN_BASE_ADDR + SCDR_OFFSET);
    const uint8_t *inb = (const uint8_t *)prefix;
    uint32_t r_bytes, scmr_val;

    if (alg == OP_ALG_SHAKE128) {
        r_bytes = SHA3_BLOCK_SIZE_SHAKE128;
        scmr_val = SCMR_SHAKE128;
    } else if (alg == OP_ALG_SHAKE256) {
        r_bytes = SHA3_BLOCK_SIZE_SHAKE256;
        scmr_val = SCMR_SHAKE256;
    } else {
        return SHA3_ERR_ARG;
    }

    if (prefix == NULL && prefix_len != 0U) {
        return SHA3_ERR_NULL_PTR;
    }

    if (tail_len == 0U) {
        uint32_t rem = prefix_len & 3U;
        uint32_t full = prefix_len & ~3U;
        if (prefix_len >= r_bytes) {
            return SHA3_ERR_INVALID_LEN;
        }
        if (rem != 0U) {
            uint32_t tw = 0U;
            for (uint32_t i = 0U; i < rem; ++i) {
                tw |= (uint32_t)inb[full + i] << (8U * i);
            }
            tail_word = tw;
            tail_len = rem;
            prefix_len = full;
        }
    } else {
        if (tail_len > 3U || (prefix_len & 3U) != 0U || (prefix_len + tail_len) >= r_bytes) {
            return SHA3_ERR_INVALID_LEN;
        }
    }

    if (!sha3_hw_reset_config(scmr_val)) {
        return SHA3_ERR_SRDONE;
    }
    sha3_reg_write(SCLEN_OFFSET, prefix_len + tail_len);
    sha3_reg_write(SCCR_OFFSET, SCCR_AE);
    sha3_write_words_scdr(scdr, inb, prefix_len >> 2);
    if (tail_len != 0U) {
        *scdr = tail_word;
    }

    g_xof_rate = (uint8_t)r_bytes;
    g_xof_state = 1U;
    return SHA3_OK;
}

uint32_t sha3_xof_squeeze(void *out, uint32_t out_bytes, int async_next)
{
    volatile uint32_t *scdr = (volatile uint32_t *)(uintptr_t)(SHA3CHAIN_BASE_ADDR + SCDR_OFFSET);
    uint32_t r_bytes = g_xof_rate;
    uint8_t *outb = (uint8_t *)out;
    uint8_t st = g_xof_state;

    if (out == NULL && out_bytes != 0U) {
        return SHA3_ERR_NULL_PTR;
    }
    if (r_bytes == 0U) {
        return SHA3_ERR_SRDONE;
    }
    if (out_bytes == 0U) {
        return SHA3_OK;
    }

    while (out_bytes > 0U) {
        uint32_t take = (out_bytes < r_bytes) ? out_bytes : r_bytes;
        if (st == 0U) {
            sha3_reg_write(SCSR_OFFSET, 0U);
            sha3_reg_write(SCCR_OFFSET, SCCR_AE_SHAKE);
        }
        if (!sha3_wait_mask(SCSR_OFFSET, SCSR_DONE)) {
            g_xof_state = 0U;
            return SHA3_ERR_SRDONE;
        }
        st = 0U;
        sha3_read_bytes_scdr(scdr, outb, take);
        outb += take;
        out_bytes -= take;
    }

    if (async_next) {
        sha3_reg_write(SCSR_OFFSET, 0U);
        sha3_reg_write(SCCR_OFFSET, SCCR_AE_SHAKE);
        g_xof_state = 1U;
    } else {
        g_xof_state = 0U;
    }
    return SHA3_OK;
}

/* --------------------------------------------------------------------------
 * [驱动优化 5] 标准流式与单包哈希接口：
 *   - 对齐完整块直通 SCDR 零拷贝；
 *   - sha3_squeeze 按 params.output_size 读取字数，修正 SHA3-512 (64 B) 等非 XOF 读取长度；
 *   - 全部硬件状态等待统一使用有界轮询。
 * -------------------------------------------------------------------------- */
uint32_t sha3_init(uint8_t alg, void *s, uint32_t s_len)
{
    sha3_alg_params_t params;
    sha3_ctx_t *pCtx;
    if (sha3_get_algorithm_params(alg, &params) != SHA3_OK) return SHA3_ERR_ARG;
    if (s_len == 0U) return SHA3_ERR_INVALID_LEN;
    if (s == NULL) return SHA3_ERR_NULL_PTR;

    pCtx = (sha3_ctx_t *)s;
    pCtx->pos = 0U;
    pCtx->IS_FINALIZED = 0U;

    if (!sha3_hw_reset_config(params.scmr_val)) return SHA3_ERR_SRDONE;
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
    if (s == NULL || (input == NULL && input_len != 0U)) return SHA3_ERR_NULL_PTR;
    if (s_len == 0U) return SHA3_ERR_INVALID_LEN;
    if (input_len == 0U) return SHA3_OK;

    r = params.block_size;
    while (remain > 0U) {
        /* 零拷贝直吸路径：缓冲为空、余量 >= 速率块且 4 字节对齐时直接送入 SCDR */
        if (pCtx->pos == 0U && remain >= r && (((uintptr_t)in & 3U) == 0U)) {
            hw_sha3_absorb_block(in, r);
            if (!sha3_wait_mask(SCSR_OFFSET, SCSR_LOOP_DONE)) return SHA3_ERR_SRDONE;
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
            if (!sha3_wait_mask(SCSR_OFFSET, SCSR_LOOP_DONE)) return SHA3_ERR_SRDONE;
            sha3_reg_write(SCSR_OFFSET, 0U);
            pCtx->pos = 0U;
        }
    }

    return SHA3_OK;
}

uint32_t sha3_squeeze(uint8_t alg, void *s, uint32_t s_len, uint8_t *output, uint32_t output_len)
{
    sha3_alg_params_t params;
    uint8_t out_block_size;
    sha3_ctx_t *pCtx;
    uint8_t firstSqueeze = 0U;
    volatile uint32_t *scdr = (volatile uint32_t *)(uintptr_t)(SHA3CHAIN_BASE_ADDR + SCDR_OFFSET);

    if (sha3_get_algorithm_params(alg, &params) != SHA3_OK) return SHA3_ERR_ARG;
    if (output == NULL || s == NULL) return SHA3_ERR_NULL_PTR;
    if (output_len == 0U || s_len == 0U) return SHA3_ERR_INVALID_LEN;

    /* 按算法有效输出块大小（SHAKE 为速率块，SHA3-224/256/384/512 为摘要长度）读取 FIFO */
    out_block_size = params.output_size;
    pCtx = (sha3_ctx_t *)s;

    if (0x5aU != pCtx->IS_FINALIZED) {
        uint32_t words = pCtx->pos >> 2;
        uint32_t rem = pCtx->pos & 3U;
        sha3_reg_write(SCLEN_OFFSET, pCtx->pos);
        sha3_reg_write(SCCR_OFFSET, SCCR_AE);
        sha3_write_words_scdr(scdr, pCtx->buf, words);
        if (rem != 0U) {
            uint32_t last = 0U;
            for (uint32_t i = 0U; i < rem; ++i) {
                last |= (uint32_t)pCtx->buf[(words << 2) + i] << (8U * i);
            }
            *scdr = last;
        }
        if (!sha3_wait_mask(SCSR_OFFSET, SCSR_DONE)) return SHA3_ERR_SRDONE;
        pCtx->pos = out_block_size;
        pCtx->IS_FINALIZED = 0x5aU;
        firstSqueeze = 0x5aU;
    }

    while (output_len > 0U) {
        if (pCtx->pos < out_block_size) {
            uint32_t avail = (uint32_t)(out_block_size - pCtx->pos);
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
            if (!sha3_wait_mask(SCSR_OFFSET, SCSR_DONE)) return SHA3_ERR_SRDONE;
        }
        firstSqueeze = 0U;
        /* 零拷贝直读路径：输出余量 >= 有效块且 4 字节对齐时直接从 SCDR 写入 output */
        if (output_len >= out_block_size && (((uintptr_t)output & 3U) == 0U)) {
            sha3_read_words_scdr(scdr, output, out_block_size >> 2);
            output += out_block_size;
            output_len -= out_block_size;
        } else {
            sha3_read_words_scdr(scdr, pCtx->buf, out_block_size >> 2);
            pCtx->pos = 0U;
        }
    }

    return SHA3_OK;
}

uint32_t sha3_hash(uint8_t alg, const uint8_t *input, uint32_t input_len, uint8_t *output, uint32_t output_len)
{
    sha3_alg_params_t params;
    const uint8_t *in_ptr = input;
    uint8_t *out_ptr = output;
    uint32_t remain_len = input_len;
    uint32_t out_remain = output_len;
    uint32_t flag = 0U;
    volatile uint32_t *scdr = (volatile uint32_t *)(uintptr_t)(SHA3CHAIN_BASE_ADDR + SCDR_OFFSET);

    if ((input == NULL && input_len != 0U) || output == NULL) return SHA3_ERR_NULL_PTR;
    if (output_len == 0U) return SHA3_ERR_INVALID_LEN;
    if (sha3_get_algorithm_params(alg, &params) != SHA3_OK) return SHA3_ERR_ARG;

    if (!sha3_hw_reset_config(params.scmr_val)) return SHA3_ERR_SRDONE;

    if (remain_len == 0U) {
        sha3_reg_write(SCLEN_OFFSET, 0U);
        sha3_reg_write(SCCR_OFFSET, SCCR_AE);
    }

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
            for (uint32_t i = 0U; i < rem; ++i) {
                last |= (uint32_t)in_ptr[base_idx + i] << (8U * i);
            }
            *scdr = last;
        }

        if (remain_len >= params.block_size) {
            if (!sha3_wait_mask(SCSR_OFFSET, SCSR_LOOP_DONE)) return SHA3_ERR_SRDONE;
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

    if (!sha3_wait_mask(SCSR_OFFSET, SCSR_DONE)) return SHA3_ERR_SRDONE;

    const uint32_t out_block_words = params.output_size >> 2;
    while (out_remain > 0U) {
        uint32_t take_bytes = (out_remain < params.output_size) ? out_remain : params.output_size;
        uint32_t take_words = take_bytes >> 2;
        uint32_t rem = take_bytes & 3U;
        uint32_t consumed = take_words;

        sha3_read_words_scdr(scdr, out_ptr, take_words);
        out_ptr += (take_words << 2);

        if (rem > 0U) {
            uint32_t w = *scdr;
            for (uint32_t j = 0U; j < rem; ++j) {
                out_ptr[j] = (uint8_t)(w >> (8U * j));
            }
            out_ptr += rem;
            ++consumed;
        }
        out_remain -= take_bytes;

        if (out_remain > 0U) {
            for (; consumed < out_block_words; ++consumed) {
                (void)*scdr;
            }
            sha3_reg_write(SCSR_OFFSET, 0U);
            sha3_reg_write(SCCR_OFFSET, SCCR_AE_SHAKE);
            if (!sha3_wait_mask(SCSR_OFFSET, SCSR_DONE)) return SHA3_ERR_SRDONE;
        }
    }

    sha3_reg_write(SCSR_OFFSET, 0U);
    sha3_reg_write(SCCFG_OFFSET, SCCFG_SHA3_CLR);
    return SHA3_OK;
}

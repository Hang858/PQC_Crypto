/* ==========================================================================
 * TS300V 硬件 NTT 底层通用驱动实现（算法无关）
 *
 * [驱动优化总览] 相对原版驱动的集中改进：
 *   1. 逻辑槽位 6 原语接口（init/load/store/start/wait/clear）统一替代分散的偏移搬运
 *      与算法专属适配层，单一编译开关 NTT_USE_DMA 控制搬运通道，彻底解耦算法标识；
 *   2. 缓存模式寄存器非模式位（g_nttmr_base）与槽位移位参数（g_slot_shift/words/max），
 *      初始化一次使能 NTTIER 并清残留 DONE，旋转因子表固定走 4 字展开 PIO 写入 NTT_RAM3；
 *   3. 对齐块搬运支持 32-bit 4 字突发双向 DMA（DMAC_MSIZE_4 + fence iorw, iorw + 故障透传）
 *      与严格别名安全的 4 字展开 PIO；
 *   4. 驱动内置异步运行态（g_ntt_busy），搬运与下次启动前自动串行化在途运算，避免竞态，
 *      有界超时与总线错误直接返回 NTT_ERROR 向上透传；
 *   5. 统一 ntt_ll_clear(num_slots) 停机重试、4 字展开清零与迟到 DONE 二次补擦。
 * ========================================================================== */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#if defined(__has_include)
#  if __has_include("config.h")
#    include "config.h"
#  endif
#endif
#include "ntt_reg.h"
#include "ntt_ll_drv.h"

/* --------------------------------------------------------------------------
 * [驱动优化 1] 通用 DMA 编译开关与运行统计计数器（无任何算法宏耦合）
 * -------------------------------------------------------------------------- */
#ifndef NTT_USE_DMA
#define NTT_USE_DMA 0
#endif

#if NTT_USE_DMA
#include "dw_ahb_dmac.h"
#define DMAC_CH_NTT     0U
#define DMAC_SPINS      2000000U
static uint8_t g_dmac_ready = 0U;
#endif

#define NTT_POLL_SPINS  2000000U

/* 弱符号统计计数器：板端测试可直接读取或覆写，关闭 DMA 时保持 0 */
__attribute__((weak)) volatile uint32_t ntt_dma_calls = 0U;
__attribute__((weak)) volatile uint32_t ntt_dma_timeouts = 0U;
__attribute__((weak)) volatile uint32_t ntt_dma_bus_errors = 0U;

/* --------------------------------------------------------------------------
 * [驱动优化 2] 驱动内部状态：模式寄存器缓存、槽位几何与异步忙标志
 * -------------------------------------------------------------------------- */
static uint32_t g_nttmr_base = 0U;
static uint32_t g_slot_shift = 0U;
static uint32_t g_slot_words = 0U;
static uint32_t g_max_slots  = 0U;
static uint8_t  g_ntt_busy   = 0U;

static inline void ntt_io_fence(void)
{
#if defined(__riscv)
    __asm__ volatile("fence iorw, iorw" ::: "memory");
#else
    __asm__ volatile("" ::: "memory");
#endif
}

static inline uint32_t ntt_reg_read(uint32_t offset)
{
    return *(volatile uint32_t *)((uintptr_t)NTT_REG_BASE_ADDR + offset);
}

static inline void ntt_reg_write(uint32_t offset, uint32_t val)
{
    *(volatile uint32_t *)((uintptr_t)NTT_REG_BASE_ADDR + offset) = val;
}

/* --------------------------------------------------------------------------
 * [驱动优化 3] 4 字展开对齐安全 PIO 与 32-bit 4 字突发双向 DMA（MSIZE=4）：
 *   - PIO 路径在 4 字节对齐时按 4 字展开搬运，降低循环分支开销，非对齐安全回退；
 *   - DMA 路径用于数据 RAM <-> NTT_RAM1 双向搬运，前后插入 fence iorw, iorw 保证内存序，
 *     超时或总线错误直接返回 NTT_ERROR 向上透传。
 * -------------------------------------------------------------------------- */
static inline void ntt_pio_write_words(volatile uint32_t *dst, const uint8_t *src, uint32_t words)
{
    uint32_t i = 0U;
    if ((((uintptr_t)src & 3U) == 0U)) {
        for (; i + 4U <= words; i += 4U, src += 16U) {
            uint32_t w0, w1, w2, w3;
#if defined(__GNUC__) || defined(__clang__)
            const uint8_t *p = (const uint8_t *)__builtin_assume_aligned(src, 4);
#else
            const uint8_t *p = src;
#endif
            memcpy(&w0, p + 0U, 4U);
            memcpy(&w1, p + 4U, 4U);
            memcpy(&w2, p + 8U, 4U);
            memcpy(&w3, p + 12U, 4U);
            dst[i + 0U] = w0;
            dst[i + 1U] = w1;
            dst[i + 2U] = w2;
            dst[i + 3U] = w3;
        }
        for (; i < words; ++i, src += 4U) {
            uint32_t w;
            memcpy(&w, src, 4U);
            dst[i] = w;
        }
    } else {
        for (; i < words; ++i, src += 4U) {
            uint32_t w;
            memcpy(&w, src, 4U);
            dst[i] = w;
        }
    }
}

static inline void ntt_pio_read_words(uint8_t *dst, const volatile uint32_t *src, uint32_t words)
{
    uint32_t i = 0U;
    if ((((uintptr_t)dst & 3U) == 0U)) {
        for (; i + 4U <= words; i += 4U, dst += 16U) {
            uint32_t w0 = src[i + 0U];
            uint32_t w1 = src[i + 1U];
            uint32_t w2 = src[i + 2U];
            uint32_t w3 = src[i + 3U];
#if defined(__GNUC__) || defined(__clang__)
            uint8_t *p = (uint8_t *)__builtin_assume_aligned(dst, 4);
#else
            uint8_t *p = dst;
#endif
            memcpy(p + 0U, &w0, 4U);
            memcpy(p + 4U, &w1, 4U);
            memcpy(p + 8U, &w2, 4U);
            memcpy(p + 12U, &w3, 4U);
        }
        for (; i < words; ++i, dst += 4U) {
            uint32_t w = src[i];
            memcpy(dst, &w, 4U);
        }
    } else {
        for (; i < words; ++i, dst += 4U) {
            uint32_t w = src[i];
            memcpy(dst, &w, 4U);
        }
    }
}

#if NTT_USE_DMA
static int32_t ntt_dma_xfer(uintptr_t dst, uintptr_t src, uint32_t words)
{
    dmac_xfer_t x;
    dmac_status_t st;

    if (words == 0U) {
        return NTT_SUCCESS;
    }
    if (!g_dmac_ready) {
        dmac_init();
        g_dmac_ready = 1U;
    }
    dmac_build_mem_to_mem(&x, (uint32_t)src, (uint32_t)dst,
                          words, DMAC_WIDTH_32, DMAC_MSIZE_4);
    ntt_io_fence();
    dmac_start(DMAC_CH_NTT, &x);
    ++ntt_dma_calls;
    st = dmac_wait(DMAC_CH_NTT, DMAC_SPINS);
    ntt_io_fence();

    if (st == DMAC_ERR_TIMEOUT) {
        ++ntt_dma_timeouts;
        return NTT_ERROR;
    }
    if (st != DMAC_OK) {
        ++ntt_dma_bus_errors;
        return NTT_ERROR;
    }
    return NTT_SUCCESS;
}
#endif

static int32_t ntt_write_words(uintptr_t ram_addr, const void *src, uint32_t words)
{
#if NTT_USE_DMA
    if (words >= 16U && ((((uintptr_t)src | ram_addr) & 3U) == 0U)) {
        return ntt_dma_xfer(ram_addr, (uintptr_t)src, words);
    }
#endif
    ntt_pio_write_words((volatile uint32_t *)ram_addr, (const uint8_t *)src, words);
    return NTT_SUCCESS;
}

static int32_t ntt_read_words(void *dst, uintptr_t ram_addr, uint32_t words)
{
#if NTT_USE_DMA
    if (words >= 16U && ((((uintptr_t)dst | ram_addr) & 3U) == 0U)) {
        return ntt_dma_xfer((uintptr_t)dst, ram_addr, words);
    }
#endif
    ntt_pio_read_words((uint8_t *)dst, (const volatile uint32_t *)ram_addr, words);
    return NTT_SUCCESS;
}

/* --------------------------------------------------------------------------
 * [驱动优化 4] 统一初始化与槽位运算原语：
 *   - 驱动维护 g_ntt_busy：启动或搬运前若存在在途运算自动等待完成，消除竞态；
 *   - 空闲时调用 ntt_ll_wait() 直接返回，无多余 MMIO 访问；
 *   - 超时时保留 g_ntt_busy = 1 并返回 NTT_ERROR，配合安全擦除防迟到写回。
 * -------------------------------------------------------------------------- */
int32_t ntt_ll_init(const ntt_ll_cfg_t *cfg)
{
    uint32_t coenum, deg_shift, elem_shift, mr;

    if (cfg == NULL || cfg->omega_words > 0x1000U ||
        cfg->layers < 5U || cfg->layers > 8U ||
        cfg->param_d < 8U || cfg->param_d > 16U) {
        return NTT_ERROR;
    }

    if (cfg->degree == 256U) {
        coenum = NTTMR_COENUM_256;
        deg_shift = 8U;
    } else if (cfg->degree == 512U) {
        coenum = NTTMR_COENUM_512;
        deg_shift = 9U;
    } else if (cfg->degree == 1024U) {
        coenum = NTTMR_COENUM_1024;
        deg_shift = 10U;
    } else {
        return NTT_ERROR;
    }

    if (cfg->elem_bits == 16U) {
        elem_shift = 1U;
    } else if (cfg->elem_bits == 32U) {
        elem_shift = 2U;
    } else {
        return NTT_ERROR;
    }

    mr = coenum |
         ((uint32_t)(8U - cfg->layers) << NTTMR_LOOP_SHIFT) |
         ((cfg->elem_bits == 32U) ? NTTMR_SEL_32BIT : NTTMR_SEL_16BIT) |
         ((uint32_t)(cfg->param_d - 8U) << NTTMR_PARAM_D_SHIFT);

    g_ntt_busy   = 0U;
    g_nttmr_base = mr & ~NTTMR_MODE_MASK;
    g_slot_shift = deg_shift + elem_shift;
    g_slot_words = 1U << (g_slot_shift - 2U);
    g_max_slots  = NTT_MAX_RAM1_SIZE >> g_slot_shift;

    /* 旋转因子表常位于只读指令区（DMAC 不可访问），初始化仅执行一次，固定走 4 字展开 PIO */
    if (cfg->omega != NULL && cfg->omega_words != 0U) {
        ntt_pio_write_words((volatile uint32_t *)(uintptr_t)NTT_RAM3_BASE_ADDR,
                            (const uint8_t *)cfg->omega, cfg->omega_words);
    }
    ntt_reg_write(NTTMODQ_OFFSET, cfg->mod_q);
    ntt_reg_write(NTTMR_OFFSET, g_nttmr_base);
    /* 初始化阶段一次使能 IE 并清除残留 DONE 位，避免热路径重复写 NTTIER */
    ntt_reg_write(NTTIER_OFFSET, NTTIER_IE_ENABLE);
    ntt_reg_write(NTTSR_OFFSET, NTTSR_DONE_CLEAR);

#if NTT_USE_DMA
    dmac_init();
    g_dmac_ready = 1U;
#endif
    return NTT_SUCCESS;
}

int32_t ntt_ll_wait(void)
{
    if (!g_ntt_busy) {
        return NTT_SUCCESS;
    }
    uint32_t spins = NTT_POLL_SPINS;
    while ((ntt_reg_read(NTTSR_OFFSET) & NTTSR_DONE_MASK) != NTTSR_DONE_DONE) {
        if (--spins == 0U) {
            return NTT_ERROR;
        }
    }
    ntt_reg_write(NTTSR_OFFSET, NTTSR_DONE_CLEAR);
    g_ntt_busy = 0U;
    return NTT_SUCCESS;
}

int32_t ntt_ll_load(uint32_t slot, const void *src)
{
    if (src == NULL || slot >= g_max_slots) {
        return NTT_ERROR;
    }
    if (g_ntt_busy && ntt_ll_wait() != NTT_SUCCESS) {
        return NTT_ERROR;
    }
    return ntt_write_words((uintptr_t)NTT_RAM1_BASE_ADDR + (slot << g_slot_shift),
                           src, g_slot_words);
}

int32_t ntt_ll_store(void *dst, uint32_t slot)
{
    if (dst == NULL || slot >= g_max_slots) {
        return NTT_ERROR;
    }
    if (g_ntt_busy && ntt_ll_wait() != NTT_SUCCESS) {
        return NTT_ERROR;
    }
    return ntt_read_words(dst, (uintptr_t)NTT_RAM1_BASE_ADDR + (slot << g_slot_shift),
                          g_slot_words);
}

int32_t ntt_ll_start(uint32_t op, uint32_t slot_a, uint32_t slot_b, uint32_t slot_res)
{
    uint32_t sh = g_slot_shift;

    if (op > NTTMR_MODE_POLY_SUB || slot_a >= g_max_slots || slot_res >= g_max_slots) {
        return NTT_ERROR;
    }
    if (op >= NTTMR_MODE_PWM7 && slot_b >= g_max_slots) {
        return NTT_ERROR;
    }
    if (g_ntt_busy && ntt_ll_wait() != NTT_SUCCESS) {
        return NTT_ERROR;
    }

    ntt_reg_write(NTTOPA_OFFSET, slot_a << sh);
    if (op >= NTTMR_MODE_PWM7) {
        ntt_reg_write(NTTOPB_OFFSET, slot_b << sh);
    }
    ntt_reg_write(NTTRES_OFFSET, slot_res << sh);
    ntt_reg_write(NTTMR_OFFSET, g_nttmr_base | op);
    ntt_reg_write(NTTCR_OFFSET, NTTCR_AE);
    g_ntt_busy = 1U;
    return NTT_SUCCESS;
}

/* --------------------------------------------------------------------------
 * [驱动优化 5] 退出前安全擦除片上 NTT_RAM1（num_slots=0 表示清全片 8 KB）：
 *   先确认在途硬件运算停机（若曾超时则最多重试 4 轮），再 4 字展开清零并加屏障；
 *   若擦除后检测到迟到 DONE，则执行二次补擦，防止硬件迟到写回残留敏感系数。
 * -------------------------------------------------------------------------- */
static void ntt_zero_ram1_words(uint32_t words)
{
    volatile uint32_t *p = (volatile uint32_t *)(uintptr_t)NTT_RAM1_BASE_ADDR;
    uint32_t i = 0U;
    for (; i + 4U <= words; i += 4U) {
        p[i + 0U] = 0U;
        p[i + 1U] = 0U;
        p[i + 2U] = 0U;
        p[i + 3U] = 0U;
    }
    for (; i < words; ++i) {
        p[i] = 0U;
    }
    ntt_io_fence();
}

void ntt_ll_clear(uint32_t num_slots)
{
    uint32_t words = (num_slots == 0U || num_slots >= g_max_slots)
                   ? (NTT_MAX_RAM1_SIZE >> 2)
                   : (num_slots * g_slot_words);

    if (g_ntt_busy) {
        for (uint32_t attempt = 0U; attempt < 4U && g_ntt_busy; ++attempt) {
            (void)ntt_ll_wait();
        }
    }
    ntt_zero_ram1_words(words);
    if (g_ntt_busy && (ntt_reg_read(NTTSR_OFFSET) & NTTSR_DONE_MASK) == NTTSR_DONE_DONE) {
        ntt_reg_write(NTTSR_OFFSET, NTTSR_DONE_CLEAR);
        g_ntt_busy = 0U;
        ntt_zero_ram1_words(words);
    }
}

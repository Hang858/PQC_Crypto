#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "ntt_reg.h"
#define NTT_SUCCESS 0
#define NTT_ERROR (-1)
#include "ntt_ll_drv.h"
#ifdef LAC_USE_DMA
#include "dw_ahb_dmac.h"
#endif

static uint8_t g_is_16bit = 0;
/* [核验说明] 缓存 ntt_init() 写入的 NTTMR 非模式位，避免每次启动算子对 MMIO 做读改写。 */
static uint32_t g_nttmr_base = 0;

#ifdef LAC_USE_DMA
volatile uint32_t lac_dma_calls, lac_dma_errors, lac_dma_timeouts;
static uint8_t g_dmac_ready = 0;
#define DMAC_CH_NTT     0U
#define DMAC_SPINS      2000000U
#endif
#define NTT_POLL_SPINS  2000000U

static inline void ntt_io_fence(void) {
#if defined(__riscv)
    __asm__ volatile("fence iorw, iorw" ::: "memory");
#else
    __asm__ volatile("" ::: "memory");
#endif
}

static inline uint32_t ntt_reg_read(uint32_t offset) {
    return *(volatile uint32_t *)((uintptr_t)NTT_REG_BASE_ADDR + offset);
}

void ntt_reg_write(uint32_t offset, uint32_t val) {
    *(volatile uint32_t *)((uintptr_t)NTT_REG_BASE_ADDR + offset) = val;
}

static inline void ntt_pio_write_words(volatile uint32_t *dst, const uint8_t *src, uint32_t words) {
    uint32_t i = 0;
    if ((((uintptr_t)src & 3U) == 0U)) {
        const uint32_t *s = (const uint32_t *)(const void *)src;
        for (; i + 4U <= words; i += 4U) {
            uint32_t w0 = s[i + 0U];
            uint32_t w1 = s[i + 1U];
            uint32_t w2 = s[i + 2U];
            uint32_t w3 = s[i + 3U];
            dst[i + 0U] = w0;
            dst[i + 1U] = w1;
            dst[i + 2U] = w2;
            dst[i + 3U] = w3;
        }
        for (; i < words; ++i) {
            dst[i] = s[i];
        }
    } else {
        for (; i < words; ++i) {
            uint32_t w;
            memcpy(&w, src + (i << 2), sizeof(w));
            dst[i] = w;
        }
    }
}

static inline void ntt_pio_read_words(uint8_t *dst, const volatile uint32_t *src, uint32_t words) {
    uint32_t i = 0;
    if ((((uintptr_t)dst & 3U) == 0U)) {
        uint32_t *d = (uint32_t *)(void *)dst;
        for (; i + 4U <= words; i += 4U) {
            uint32_t w0 = src[i + 0U];
            uint32_t w1 = src[i + 1U];
            uint32_t w2 = src[i + 2U];
            uint32_t w3 = src[i + 3U];
            d[i + 0U] = w0;
            d[i + 1U] = w1;
            d[i + 2U] = w2;
            d[i + 3U] = w3;
        }
        for (; i < words; ++i) {
            d[i] = src[i];
        }
    } else {
        for (; i < words; ++i) {
            uint32_t w = src[i];
            memcpy(dst + (i << 2), &w, sizeof(w));
        }
    }
}

#ifdef LAC_USE_DMA
/* [核验说明] 双向 32 位 4 字突发 DMA（DMAC_MSIZE_4，与 TS300V 实板 BiT 驱动配置一致）：
 * 仅用于 DLM <-> NTT_RAM1 传输，前后插入 fence iorw, iorw 保证内存序；异常时回退 CPU PIO。 */
static int32_t ntt_dma_xfer(uintptr_t dst, uintptr_t src, uint32_t words) {
    dmac_xfer_t x;
    dmac_status_t st;

    if (!g_dmac_ready) {
        dmac_init();
        g_dmac_ready = 1U;
    }
    dmac_build_mem_to_mem(&x, (uint32_t)src, (uint32_t)dst,
                          words, DMAC_WIDTH_32, DMAC_MSIZE_4);
    ntt_io_fence();
    ++lac_dma_calls;
    dmac_start(DMAC_CH_NTT, &x);
    st = dmac_wait(DMAC_CH_NTT, DMAC_SPINS);
    ntt_io_fence();
    if (st == DMAC_ERR_TIMEOUT) ++lac_dma_timeouts;
    else if (st != DMAC_OK) ++lac_dma_errors;
    return (st == DMAC_OK) ? NTT_SUCCESS : NTT_ERROR;
}
#endif

static void ntt_write_words(uintptr_t ram_addr, const void *src, uint32_t words) {
#ifdef LAC_USE_DMA
    if (words >= 16U && ((((uintptr_t)src | ram_addr) & 3U) == 0U) &&
        ntt_dma_xfer(ram_addr, (uintptr_t)src, words) == NTT_SUCCESS) {
        return;
    }
#endif
    ntt_pio_write_words((volatile uint32_t *)ram_addr, (const uint8_t *)src, words);
}

static void ntt_read_words(void *dst, uintptr_t ram_addr, uint32_t words) {
#ifdef LAC_USE_DMA
    if (words >= 16U && ((((uintptr_t)dst | ram_addr) & 3U) == 0U) &&
        ntt_dma_xfer((uintptr_t)dst, ram_addr, words) == NTT_SUCCESS) {
        return;
    }
#endif
    ntt_pio_read_words((uint8_t *)dst, (const volatile uint32_t *)ram_addr, words);
}

void ntt_write_ram16(uint16_t *ram_addr, uint16_t const *data, uint32_t length) {
    ntt_write_words((uintptr_t)ram_addr, data, length >> 1);
}

static inline void ntt_read_ram16(uint16_t const *ram_addr, uint16_t *data, uint32_t length) {
    ntt_read_words(data, (uintptr_t)ram_addr, length >> 1);
}

static inline uint32_t is_16bit(uint32_t mr_value) {
    return (mr_value & NTTMR_SEL_MASK) == NTTMR_SEL_16BIT;
}

/* [核验说明] 异步启动硬件 NTT/INTT/PWM7/POLY_ADD 算子，允许 CPU 在 DLM 上并行采样或打包。 */
int32_t ntt_start_op(uint32_t mode, uint32_t opa_off, uint32_t opb_off, uint32_t res_off) {
    ntt_reg_write(NTTOPA_OFFSET, opa_off);
    if (mode == NTTMR_MODE_PWM7 || mode == NTTMR_MODE_PWM8 ||
        mode == NTTMR_MODE_POLY_ADD || mode == NTTMR_MODE_POLY_SUB) {
        ntt_reg_write(NTTOPB_OFFSET, opb_off);
    }
    ntt_reg_write(NTTRES_OFFSET, res_off);
    ntt_reg_write(NTTMR_OFFSET, g_nttmr_base | (mode & NTTMR_MODE_MASK));
    ntt_reg_write(NTTCR_OFFSET, NTTCR_AE);
    return NTT_SUCCESS;
}

/* [核验说明] 有界轮询等待 NTT 硬件完成并清除 DONE 标志，避免异常死循环。 */
int32_t ntt_wait_done(void) {
    uint32_t spins = NTT_POLL_SPINS;
    while ((ntt_reg_read(NTTSR_OFFSET) & NTTSR_DONE_MASK) != NTTSR_DONE_DONE) {
        if (--spins == 0U) {
            return NTT_ERROR;
        }
    }
    ntt_reg_write(NTTSR_OFFSET, NTTSR_DONE_CLEAR);
    return NTT_SUCCESS;
}

int32_t ntt_write_poly16(uint32_t ram_off, const int16_t *src) {
    if (!src || ram_off > NTT_MAX_RAM1_SIZE - 512U || (ram_off & 3U)) {
        return NTT_ERROR;
    }
    ntt_write_words((uintptr_t)NTT_RAM1_BASE_ADDR + ram_off, src, 128U);
    return NTT_SUCCESS;
}

int32_t ntt_read_poly16(int16_t *dst, uint32_t ram_off) {
    if (dst == NULL || ram_off > NTT_MAX_RAM1_SIZE - 512U || (ram_off & 3U)) {
        return NTT_ERROR;
    }
    ntt_read_words(dst, (uintptr_t)NTT_RAM1_BASE_ADDR + ram_off, 128U);
    return NTT_SUCCESS;
}

/* [核验说明] 退出前清零 NTT_RAM1 中已用区域，避免秘密多项式残留。 */
void ntt_clear_ram1(uint32_t num_bytes) {
    if (num_bytes > NTT_MAX_RAM1_SIZE) {
        num_bytes = NTT_MAX_RAM1_SIZE;
    }
    volatile uint32_t *p = (volatile uint32_t *)(uintptr_t)NTT_RAM1_BASE_ADDR;
    uint32_t words = (num_bytes + 3U) >> 2;
    uint32_t i = 0;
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

int32_t ntt_op(uint32_t mode) {
    ntt_reg_write(NTTMR_OFFSET, g_nttmr_base | (mode & NTTMR_MODE_MASK));
    ntt_reg_write(NTTCR_OFFSET, NTTCR_AE);
    return ntt_wait_done();
}

int32_t ntt_init(uint32_t const *omega, uint32_t omega_length, uint32_t mod_q, int32_t mr_value) {
    if (omega_length > 0x1000U) {
        return NTT_ERROR;
    }
    /* [核验说明] 旋转因子表位于 ILM 只读区，初始化仅执行一次，直接用 CPU 写入 NTT_RAM3 更安全。 */
    if (omega != NULL && omega_length != 0U) {
        ntt_pio_write_words((volatile uint32_t *)(uintptr_t)NTT_RAM3_BASE_ADDR,
                            (const uint8_t *)omega, omega_length);
    }
    ntt_reg_write(NTTMODQ_OFFSET, mod_q);
    ntt_reg_write(NTTMR_OFFSET, (uint32_t)mr_value);
    /* [核验说明] 仅在初始化阶段使能 IE 并清残留 DONE，避免热路径重复写 NTTIER。 */
    ntt_reg_write(NTTIER_OFFSET, NTTIER_IE_ENABLE);
    ntt_reg_write(NTTSR_OFFSET, NTTSR_DONE_CLEAR);

    g_nttmr_base = (uint32_t)mr_value & ~NTTMR_MODE_MASK;
    g_is_16bit = (uint8_t)is_16bit((uint32_t)mr_value);

#ifdef LAC_USE_DMA
    dmac_init();
    g_dmac_ready = 1U;
#endif
    return NTT_SUCCESS;
}

int32_t ntt_set_opa(void const *opa, uint32_t ram_off, uint32_t length) {
    uint32_t bytes = length << (g_is_16bit ? 1U : 2U);
    if (ram_off > NTT_MAX_RAM1_SIZE || bytes > NTT_MAX_RAM1_SIZE - ram_off) {
        return NTT_ERROR;
    }
    if (opa != NULL) {
        if (g_is_16bit) {
            ntt_write_ram16((uint16_t *)(uintptr_t)(NTT_RAM1_BASE_ADDR + ram_off),
                            (const uint16_t *)opa, length);
        } else {
            ntt_write_words((uintptr_t)NTT_RAM1_BASE_ADDR + ram_off, opa, length);
        }
    }
    ntt_reg_write(NTTOPA_OFFSET, ram_off);
    return NTT_SUCCESS;
}

int32_t ntt_set_opb(void const *opb, uint32_t ram_off, uint32_t length) {
    uint32_t bytes = length << (g_is_16bit ? 1U : 2U);
    if (ram_off > NTT_MAX_RAM1_SIZE || bytes > NTT_MAX_RAM1_SIZE - ram_off) {
        return NTT_ERROR;
    }
    if (opb != NULL) {
        if (g_is_16bit) {
            ntt_write_ram16((uint16_t *)(uintptr_t)(NTT_RAM1_BASE_ADDR + ram_off),
                            (const uint16_t *)opb, length);
        } else {
            ntt_write_words((uintptr_t)NTT_RAM1_BASE_ADDR + ram_off, opb, length);
        }
    }
    ntt_reg_write(NTTOPB_OFFSET, ram_off);
    return NTT_SUCCESS;
}

int32_t ntt_set_res_addr(uint32_t ram_off) {
    ntt_reg_write(NTTRES_OFFSET, ram_off);
    return NTT_SUCCESS;
}

int32_t ntt_read_res(void *res, uint32_t ram_off, uint32_t length) {
    uint32_t bytes = length << (g_is_16bit ? 1U : 2U);
    if (res == NULL || length == 0U || ram_off > NTT_MAX_RAM1_SIZE ||
        bytes > NTT_MAX_RAM1_SIZE - ram_off) {
        return NTT_ERROR;
    }
    if (g_is_16bit) {
        ntt_read_ram16((uint16_t const *)(uintptr_t)(NTT_RAM1_BASE_ADDR + ram_off),
                       (uint16_t *)res, length);
    } else {
        ntt_read_words(res, (uintptr_t)NTT_RAM1_BASE_ADDR + ram_off, length);
    }
    return NTT_SUCCESS;
}

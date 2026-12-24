#ifndef _NTT_LL_DRV_H_
#define _NTT_LL_DRV_H_

#include <stdint.h>

#define NTT_SUCCESS 0
#define NTT_ERROR   (-1)

/* ==========================================================================
 * [驱动优化] TS300V 硬件 NTT 底层通用槽位 6 原语驱动接口（完全算法无关）：
 *   1. 逻辑槽位抽象（slot = 0, 1, ...）：由 ntt_ll_init() 根据多项式阶数与系数位宽
 *      自动计算槽位字节跨度与上限，隐藏 NTT_RAM1 物理偏移与寄存器位域；
 *   2. 单一编译开关 NTT_USE_DMA 自动选择 4 字突发 DMA (MSIZE=4) 或 4 字展开 PIO，
 *      旋转因子表固定 4 字 PIO 写入 NTT_RAM3（兼容只读 ILM）；
 *   3. 驱动内置异步运行态（g_ntt_busy），在搬运与下次启动前自动串行化在途运算，
 *      超时与 DMA 故障直接返回 NTT_ERROR 向上透传；
 *   4. 统一安全擦除 ntt_ll_clear(num_slots)：停机重试 + 4 字展开清零 + 迟到 DONE 补擦。
 * ========================================================================== */
typedef struct {
    const uint32_t *omega;       /* 旋转因子表指针（写入 NTT_RAM3） */
    uint32_t        omega_words; /* 旋转因子表长度（32-bit 字数） */
    uint32_t        mod_q;       /* 模数 q */
    uint16_t        degree;      /* 多项式阶数（256 / 512 / 1024） */
    uint8_t         layers;      /* 蝶形层数（5 / 6 / 7 / 8） */
    uint8_t         elem_bits;   /* 系数位宽（16 / 32） */
    uint8_t         param_d;     /* 硬件约简参数 D（8..16） */
} ntt_ll_cfg_t;

int32_t ntt_ll_init(const ntt_ll_cfg_t *cfg);
int32_t ntt_ll_load(uint32_t slot, const void *src);
int32_t ntt_ll_store(void *dst, uint32_t slot);
int32_t ntt_ll_start(uint32_t op, uint32_t slot_a, uint32_t slot_b, uint32_t slot_res);
int32_t ntt_ll_wait(void);
void    ntt_ll_clear(uint32_t num_slots);

extern volatile uint32_t ntt_dma_calls;
extern volatile uint32_t ntt_dma_timeouts;
extern volatile uint32_t ntt_dma_bus_errors;

#endif /* _NTT_LL_DRV_H_ */

/**
 * @file    mat_mul_driver.c
 * @brief   8×8 矩阵乘法加速器 通用硬件驱动辅助实现（算法无关）
 *
 * [驱动优化总览] 热路径全部由 mat_mul_driver.h 中的 8 路展开步长/转置/单行直写与
 * 原地累加内联原语承接；本文件仅保留状态查询、有界轮询与调试回读辅助函数，
 * 移除原等待循环中的 delay_us(1) 微秒延时，改为纯有界自旋轮询防死锁。
 */

#include "mat_mul_driver.h"
#include <stddef.h>

#ifdef MAT_MUL_USE_PLATFORM_IO
#ifdef __cplusplus
extern "C" {
#endif
extern void     mat_mul_platform_write32(uintptr_t addr, uint32_t data);
extern uint32_t mat_mul_platform_read32(uintptr_t addr);
#ifdef __cplusplus
}
#endif
#endif

static inline uint32_t ahb_read32(uintptr_t addr)
{
#ifdef MAT_MUL_USE_PLATFORM_IO
    return mat_mul_platform_read32(addr);
#else
    return *(volatile uint32_t *)addr;
#endif
}

mat_mul_state_t mat_mul_get_state(void)
{
    uint32_t val = ahb_read32((uintptr_t)MAT_MUL_BASE_ADDR + MAT_MUL_REG_CTRL);
    return (mat_mul_state_t)(val & MAT_MUL_STATUS_MASK);
}

uint16_t mat_mul_read_Q(void)
{
    uint32_t val = ahb_read32((uintptr_t)MAT_MUL_BASE_ADDR + MAT_MUL_REG_Q);
    return (uint16_t)(val & 0xFFFFU);
}

void mat_mul_read_A(uint16_t A[64])
{
    if (A == NULL) return;
    uintptr_t addr = (uintptr_t)MAT_MUL_BASE_ADDR + MAT_MUL_REG_A;
    for (uint32_t idx = 0U; idx < MAT_MUL_ELEMENTS; ++idx, addr += 4U) {
        A[idx] = (uint16_t)(ahb_read32(addr) & 0xFFFFU);
    }
}

void mat_mul_read_B(uint16_t B[64])
{
    if (B == NULL) return;
    uintptr_t addr = (uintptr_t)MAT_MUL_BASE_ADDR + MAT_MUL_REG_B;
    for (uint32_t idx = 0U; idx < MAT_MUL_ELEMENTS; ++idx, addr += 4U) {
        B[idx] = (uint16_t)(ahb_read32(addr) & 0xFFFFU);
    }
}

/* [驱动优化 3] 移除原循环内 delay_us(1)，改为纯有界自旋轮询兼顾低延迟与防死锁 */
int mat_mul_wait_state(mat_mul_state_t state, uint32_t timeout_ms)
{
    uint32_t spins = (timeout_ms == 0U) ? 2000000U : (timeout_ms * 20000U);
    while (mat_mul_get_state() != state) {
        if (--spins == 0U) {
            return -1;
        }
    }
    return 0;
}

/**
 * @file    mat_mul_driver.h
 * @brief   8×8 矩阵乘法加速器 (mat_mul_top) 通用硬件驱动接口（算法无关）
 *
 * 硬件通过 AHB-Lite 从机接口挂载，每个 32-bit 传输在低 16-bit 携带一个矩阵元素，
 * 矩阵采用行主序 (row-major) 存储；单次 8×8 矩阵乘固定耗时 512 周期。
 */

#ifndef MAT_MUL_DRIVER_H
#define MAT_MUL_DRIVER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==========================================================================
 * 硬件常量与寄存器映射
 * ========================================================================== */
#define MAT_MUL_SIZE         8U
#define MAT_MUL_ELEMENTS     64U
#define MAT_MUL_ELEM_BITS    16U
#define MAT_MUL_CALC_CYCLES  512U

#define MAT_MUL_REG_A        0x000U
#define MAT_MUL_REG_B        0x100U
#define MAT_MUL_REG_C        0x200U
#define MAT_MUL_REG_Q        0x300U
#define MAT_MUL_REG_CTRL     0x304U
#define MAT_MUL_ADDR_SPACE   0x400U

#ifndef MAT_MUL_BASE_ADDR
#define MAT_MUL_BASE_ADDR    0x40062000U
#endif

#define MAT_MUL_CTRL_START   0x00000001U
#define MAT_MUL_STATUS_MASK  0x00000003U

typedef enum {
    MAT_MUL_STATE_IDLE = 0x0,
    MAT_MUL_STATE_LOAD = 0x1,
    MAT_MUL_STATE_CALC = 0x2,
    MAT_MUL_STATE_DONE = 0x3
} mat_mul_state_t;

/* 调试/独立自检基础接口 */
mat_mul_state_t mat_mul_get_state(void);
uint16_t        mat_mul_read_Q(void);
void            mat_mul_read_A(uint16_t A[64]);
void            mat_mul_read_B(uint16_t B[64]);
int             mat_mul_wait_state(mat_mul_state_t state, uint32_t timeout_ms);

/* ==========================================================================
 * [驱动优化] 通用 8×8 硬件矩阵乘零开销内联原语（完全算法无关）：
 *   1. 控制与有界异步等待（mat_mul_set_q / start_fast / wait_done_fast）：
 *      分离启动与等待，支持在 512 周期硬件计算窗口内与 CPU 或其他硬件算子并发重叠；
 *      轮询带有界超时（MAT_MUL_WAIT_SPINS = 200,000），避免硬件异常死锁。
 *   2. 8 路展开步长直写、转置直写、单行寄存器直写与原地累加读出：
 *      直接按源矩阵步长、转置或上层解包后的单行 8 元素写入 A/B 并原地累加 C，
 *      消除栈中转缓冲与拷贝，且不向上层暴露 MMIO 裸指针。
 * ========================================================================== */
#ifndef MAT_MUL_USE_PLATFORM_IO

#define MAT_MUL_WAIT_SPINS 200000U

/* [驱动优化 1] 模数配置、启动与有界轮询 */
static inline int mat_mul_set_q(uint16_t q)
{
    *(volatile uint32_t *)(uintptr_t)(MAT_MUL_BASE_ADDR + MAT_MUL_REG_Q) = (uint32_t)q;
    return 0;
}

static inline void mat_mul_start_fast(void)
{
    *(volatile uint32_t *)(uintptr_t)(MAT_MUL_BASE_ADDR + MAT_MUL_REG_CTRL) = MAT_MUL_CTRL_START;
}

static inline int mat_mul_wait_done_fast(void)
{
    volatile uint32_t *ctrl = (volatile uint32_t *)(uintptr_t)(MAT_MUL_BASE_ADDR + MAT_MUL_REG_CTRL);
    uint32_t spins = MAT_MUL_WAIT_SPINS;
    while ((*ctrl & MAT_MUL_STATUS_MASK) != MAT_MUL_STATE_DONE) {
        if (--spins == 0U) {
            return -1;
        }
    }
    return 0;
}

/* [驱动优化 2] 8 路展开步长直写 A/B、转置直写 B、单行直写 A/B 与原地累加读出 C */
static inline void mat_mul_load_a(const uint16_t *src, size_t row_stride)
{
    volatile uint32_t *dst = (volatile uint32_t *)(uintptr_t)(MAT_MUL_BASE_ADDR + MAT_MUL_REG_A);
    for (uint32_t r = 0U; r < 8U; ++r, src += row_stride, dst += 8U) {
        uint32_t a0 = src[0], a1 = src[1], a2 = src[2], a3 = src[3];
        uint32_t a4 = src[4], a5 = src[5], a6 = src[6], a7 = src[7];
        dst[0] = a0; dst[1] = a1; dst[2] = a2; dst[3] = a3;
        dst[4] = a4; dst[5] = a5; dst[6] = a6; dst[7] = a7;
    }
}

static inline void mat_mul_load_b(const uint16_t *src, size_t row_stride)
{
    volatile uint32_t *dst = (volatile uint32_t *)(uintptr_t)(MAT_MUL_BASE_ADDR + MAT_MUL_REG_B);
    for (uint32_t r = 0U; r < 8U; ++r, src += row_stride, dst += 8U) {
        uint32_t b0 = src[0], b1 = src[1], b2 = src[2], b3 = src[3];
        uint32_t b4 = src[4], b5 = src[5], b6 = src[6], b7 = src[7];
        dst[0] = b0; dst[1] = b1; dst[2] = b2; dst[3] = b3;
        dst[4] = b4; dst[5] = b5; dst[6] = b6; dst[7] = b7;
    }
}

/* 列主序块 (8 x col_stride) 直接按转置写入硬件 B[r][c] = src[c*col_stride + r]，消除栈转置 */
static inline void mat_mul_load_b_T(const uint16_t *src, size_t col_stride)
{
    volatile uint32_t *base = (volatile uint32_t *)(uintptr_t)(MAT_MUL_BASE_ADDR + MAT_MUL_REG_B);
    for (uint32_t c = 0U; c < 8U; ++c, src += col_stride) {
        volatile uint32_t *dst = base + c;
        uint32_t s0 = src[0], s1 = src[1], s2 = src[2], s3 = src[3];
        uint32_t s4 = src[4], s5 = src[5], s6 = src[6], s7 = src[7];
        dst[0]  = s0; dst[8]  = s1; dst[16] = s2; dst[24] = s3;
        dst[32] = s4; dst[40] = s5; dst[48] = s6; dst[56] = s7;
    }
}

/* 单行 8 元素直写 A/B 第 row 行：供上层压缩矩阵流式解包直写，零栈缓冲且零 MMIO 指针泄露 */
static inline void mat_mul_load_a_row(uint32_t row,
                                      uint16_t a0, uint16_t a1, uint16_t a2, uint16_t a3,
                                      uint16_t a4, uint16_t a5, uint16_t a6, uint16_t a7)
{
    volatile uint32_t *dst = (volatile uint32_t *)(uintptr_t)(MAT_MUL_BASE_ADDR + MAT_MUL_REG_A)
                           + (row << 3);
    dst[0] = a0; dst[1] = a1; dst[2] = a2; dst[3] = a3;
    dst[4] = a4; dst[5] = a5; dst[6] = a6; dst[7] = a7;
}

static inline void mat_mul_load_b_row(uint32_t row,
                                      uint16_t b0, uint16_t b1, uint16_t b2, uint16_t b3,
                                      uint16_t b4, uint16_t b5, uint16_t b6, uint16_t b7)
{
    volatile uint32_t *dst = (volatile uint32_t *)(uintptr_t)(MAT_MUL_BASE_ADDR + MAT_MUL_REG_B)
                           + (row << 3);
    dst[0] = b0; dst[1] = b1; dst[2] = b2; dst[3] = b3;
    dst[4] = b4; dst[5] = b5; dst[6] = b6; dst[7] = b7;
}

static inline void mat_mul_read_c_acc(uint16_t *dst, size_t row_stride)
{
    volatile uint32_t *src = (volatile uint32_t *)(uintptr_t)(MAT_MUL_BASE_ADDR + MAT_MUL_REG_C);
    for (uint32_t r = 0U; r < 8U; ++r, dst += row_stride, src += 8U) {
        uint32_t c0 = src[0], c1 = src[1], c2 = src[2], c3 = src[3];
        dst[0] = (uint16_t)(dst[0] + c0);
        dst[1] = (uint16_t)(dst[1] + c1);
        dst[2] = (uint16_t)(dst[2] + c2);
        dst[3] = (uint16_t)(dst[3] + c3);
        uint32_t c4 = src[4], c5 = src[5], c6 = src[6], c7 = src[7];
        dst[4] = (uint16_t)(dst[4] + c4);
        dst[5] = (uint16_t)(dst[5] + c5);
        dst[6] = (uint16_t)(dst[6] + c6);
        dst[7] = (uint16_t)(dst[7] + c7);
    }
}

#endif /* !MAT_MUL_USE_PLATFORM_IO */

#ifdef __cplusplus
}
#endif

#endif /* MAT_MUL_DRIVER_H */

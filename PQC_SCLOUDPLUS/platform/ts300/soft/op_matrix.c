/* ==========================================================================
 * 统一 8×8 矩阵乘法算子（OP_mat8x8_* v2）软件参考实现（算法无关）
 *
 * 与 TS300V 硬件矩阵乘加速器（mat_mul_top）语义完全一致：
 *   - 保留常驻矩阵 A、B 寄存器状态（支持整行/双条带复用）；
 *   - q == 0 表示旁路取模（截断低 16 位，等价模 2^16）；q > 0 按模 q 约简。
 * ========================================================================== */
#include <stddef.h>
#include <stdint.h>
#include "operator_interface.h"

#ifndef MAT_HARDWARE_IMPL

static uint16_t g_mat_a[8][8];
static uint16_t g_mat_b[8][8];
static uint16_t g_mat_c[8][8];
static uint16_t g_mat_q = 0U;

int OP_mat8x8_set_q(uint16_t q)
{
    g_mat_q = q;
    return OP_SUCCESS;
}

void OP_mat8x8_load(op_mat_slot_t slot, const uint16_t *src, size_t stride)
{
    if (slot == OP_MAT_A) {
        for (uint32_t r = 0U; r < 8U; ++r, src += stride) {
            for (uint32_t c = 0U; c < 8U; ++c) {
                g_mat_a[r][c] = src[c];
            }
        }
    } else if (slot == OP_MAT_B) {
        for (uint32_t r = 0U; r < 8U; ++r, src += stride) {
            for (uint32_t c = 0U; c < 8U; ++c) {
                g_mat_b[r][c] = src[c];
            }
        }
    } else {
        for (uint32_t c = 0U; c < 8U; ++c, src += stride) {
            for (uint32_t r = 0U; r < 8U; ++r) {
                g_mat_b[r][c] = src[r];
            }
        }
    }
}

void OP_mat8x8_load_row(op_mat_slot_t slot, uint32_t row,
                        uint16_t v0, uint16_t v1, uint16_t v2, uint16_t v3,
                        uint16_t v4, uint16_t v5, uint16_t v6, uint16_t v7)
{
    uint16_t (*dst)[8];
    if (row >= 8U) {
        return;
    }
    dst = (slot == OP_MAT_A) ? g_mat_a : g_mat_b;
    dst[row][0] = v0; dst[row][1] = v1; dst[row][2] = v2; dst[row][3] = v3;
    dst[row][4] = v4; dst[row][5] = v5; dst[row][6] = v6; dst[row][7] = v7;
}

void OP_mat8x8_start(void)
{
    const uint16_t q = g_mat_q;
    const int is_pow2 = (q != 0U) && ((q & (uint16_t)(q - 1U)) == 0U);
    const uint32_t mask = (q == 0U) ? 0xFFFFU : (uint32_t)(q - 1U);

    for (uint32_t r = 0U; r < 8U; ++r) {
        for (uint32_t c = 0U; c < 8U; ++c) {
            uint32_t sum = 0U;
            for (uint32_t k = 0U; k < 8U; ++k) {
                sum += (uint32_t)g_mat_a[r][k] * (uint32_t)g_mat_b[k][c];
            }
            if (q == 0U || is_pow2) {
                g_mat_c[r][c] = (uint16_t)(sum & mask);
            } else {
                g_mat_c[r][c] = (uint16_t)(sum % q);
            }
        }
    }
}

int OP_mat8x8_wait(void)
{
    return OP_SUCCESS;
}

void OP_mat8x8_read_c_acc(uint16_t *dst, size_t stride)
{
    for (uint32_t r = 0U; r < 8U; ++r, dst += stride) {
        for (uint32_t c = 0U; c < 8U; ++c) {
            dst[c] = (uint16_t)(dst[c] + g_mat_c[r][c]);
        }
    }
}

#else
typedef int op_matrix_hw_unused_t;
#endif

/*
 * BiT-128 算法核心层槽位式 NTT 编排（N=256, q=7681, K=L=3）
 *
 * 仅通过统一算子抽象层（operator_interface.h 的 OP_ntt_* 原语）访问底层硬件/软件能力，
 * 不依赖任何平台驱动头文件或物理寄存器地址。
 *
 * 16 槽（512 B/槽）驻留布局：
 *   0..2   : 预缩放后的 pscale * NTT(s0[0..2])   — Sign 初始化写入，Sign 结束时擦除
 *   3..5   : 预缩放后的 pscale * NTT(e[0..2])    — Sign 初始化写入，Sign 结束时擦除
 *   6..8   : NTT(b[0..2]) (公钥向量)             — Sign/Verify 初始化写入
 *   9..11  : NTT(v[0..2]) (y1 / z1_tail / s0)    — 每次矩阵-向量乘前写入
 *   12     : NTT(v0)      (y0 / z0)              — 每次 Sign/Verify 写入
 *   13..15 : 临时演算槽（A[i][j] 或 NTT(c) / PWM 乘积 / 行累加器）
 */
#ifndef BIT_HW_NTT_H
#define BIT_HW_NTT_H

#include <stdint.h>
#include "params.h"

int bit_hw_ntt_init(void);
int bit_hw_ntt_failed(void);
void bit_hw_ntt_forward(int16_t a[BIT_N]);
void bit_hw_ntt_inverse(int16_t a[BIT_N]);
void bit_hw_ntt_product(int16_t out[BIT_N], const int16_t a[BIT_N], const int16_t b[BIT_N]);
void bit_hw_ntt_reduce_product_row(int16_t out[BIT_N], const int32_t acc[BIT_N]);

/* 16 槽驻留流水接口：利用异步 NTT/INTT 启动与 CPU 约简/缩放重叠执行 */
void bit_hw_ntt_load_b(const int16_t b[BIT_K][BIT_N]);
void bit_hw_ntt_load_s0(const int16_t s0[BIT_L][BIT_N]);
void bit_hw_ntt_load_y(const int16_t y[BIT_L + BIT_K + 1][BIT_N]);
void bit_hw_ntt_load_z1(int16_t z1[BIT_L + 1][BIT_N]);
void bit_hw_ntt_row_acc_slot(int is_first, const int16_t a[BIT_N], unsigned v_slot);
void bit_hw_ntt_row_finish_start(int b_slot);
void bit_hw_ntt_row_finish_read(int16_t out[BIT_N]);
void bit_hw_ntt_row_scale_signed(int16_t out[BIT_N]);

void bit_hw_ntt_prepare_se(const int16_t s0[BIT_L][BIT_N], const int16_t e[BIT_K][BIT_N]);
void bit_hw_ntt_mul_se(int16_t c_s[BIT_L][BIT_N], int16_t c_e[BIT_K][BIT_N],
                       const int16_t c_poly[BIT_N]);
void bit_hw_ntt_clear_se(void);

#endif /* BIT_HW_NTT_H */

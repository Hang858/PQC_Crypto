/**
 * @file    operator_interface.h
 * @brief   PQC 统一算子抽象层接口（OP_* v2，精简 6 + 6 + 6 正交原语）
 *
 * 架构边界与调用约定：
 *   1. 算法核心层（core/）仅包含本头文件并仅通过 OP_* 算子接口访问硬件/软件能力，
 *      严禁直接包含底层驱动头文件或访问硬件寄存器 / MMIO；
 *   2. 开启硬件加速宏（SHA3_HARDWARE_IMPL / NTT_HARDWARE_IMPL / MAT_HARDWARE_IMPL）时，
 *      本头文件通过 static inline 零开销绑定算法无关底层驱动，无额外调用或数据拷贝；
 *      关闭对应宏时自动链接 soft/ 下的等价参考实现；
 *   3. 全部算子采用显式固定参数的标准 C 函数原型（无可变参数宏分发），
 *      硬件路径对常量参数在编译期完成折叠，零额外开销；
 *   4. 所有返回状态码的 OP_* 接口统一返回 OP_SUCCESS (0) / OP_FAILURE (-1)。
 */

#ifndef OPERATOR_INTERFACE_H
#define OPERATOR_INTERFACE_H

#ifndef HARDWARE_DRIVER_H
#define HARDWARE_DRIVER_H
#endif

#include <stdint.h>
#include <stddef.h>

#if defined(__has_include)
#  if __has_include("my_config.h")
#    include "my_config.h"
#  elif __has_include("config.h")
#    include "config.h"
#  endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ==========================================================================
 * 通用状态码、算法标识与上下文大小常量
 * ========================================================================== */
#define OP_SUCCESS          0
#define OP_FAILURE          (-1)

#define OP_ALG_SHA256       1
#define OP_ALG_SM3          2
#define OP_ALG_SHAKE256     3
#define OP_ALG_SHAKE128     4
#define OP_ALG_SHA3_256     5
#define OP_ALG_SHA3_384     6
#define OP_ALG_SHA3_512     7
#define OP_ALG_SHA3_224     8

#define OP_STATE_SIZE_SM3   104
#define OP_STATE_SIZE_SHA3  208

#if defined(windows) || defined(_WIN32) || defined(_WIN64) || \
    defined(LINUX) || defined(__linux__) || defined(__linux) || defined(__APPLE__)
#include <stdlib.h>
#define ABORT_IF_FAIL(x) do { if ((x) != OP_SUCCESS) { abort(); } } while (0)
#else
#define ABORT_IF_FAIL(x) ((void)(x))
#endif

/* ==========================================================================
 * 一、哈希 / XOF 算子（6 原语）
 *   1. OP_hash(alg, out, out_len, in, in_len)
 *   2. OP_hash_init(alg, state, state_len)
 *   3. OP_hash_absorb(alg, state, state_len, in, in_len)
 *   4. OP_hash_squeeze(alg, state, state_len, out, out_len)
 *   5. OP_xof_start(alg, prefix, prefix_len, tail, tail_len)
 *      — 短种子（< 速率块）直通启动（默认异步，喂完即返回；无尾字节时 tail/tail_len 传 0）
 *   6. OP_xof_squeeze(out, out_bytes, async_next)
 *      — XOF 直挤（非末次调用 out_bytes 须为速率块整数倍；async_next = 0 同步，1 预取下一块）
 * ========================================================================== */
#ifdef SHA3_HARDWARE_IMPL

#include "sha3_interface.h"

static inline int OP_hash(uint8_t alg, void *out, int out_len, const void *in, int in_len)
{
    return (sha3_hash(alg, (const uint8_t *)in, (uint32_t)in_len,
                      (uint8_t *)out, (uint32_t)out_len) == SHA3_OK)
         ? OP_SUCCESS : OP_FAILURE;
}

static inline int OP_hash_init(uint8_t alg, void *state, int state_len)
{
    return (sha3_init(alg, state, (uint32_t)state_len) == SHA3_OK)
         ? OP_SUCCESS : OP_FAILURE;
}

static inline int OP_hash_absorb(uint8_t alg, void *state, int state_len,
                                 const void *in, int in_len)
{
    return (sha3_absorb(alg, state, (uint32_t)state_len,
                        (const uint8_t *)in, (uint32_t)in_len) == SHA3_OK)
         ? OP_SUCCESS : OP_FAILURE;
}

static inline int OP_hash_squeeze(uint8_t alg, void *state, int state_len,
                                  void *out, int out_len)
{
    return (sha3_squeeze(alg, state, (uint32_t)state_len,
                         (uint8_t *)out, (uint32_t)out_len) == SHA3_OK)
         ? OP_SUCCESS : OP_FAILURE;
}

static inline int OP_xof_start(uint8_t alg, const void *prefix, uint32_t prefix_len,
                               uint32_t tail, uint32_t tail_len)
{
    return (sha3_xof_start(alg, prefix, prefix_len, tail, tail_len) == SHA3_OK)
         ? OP_SUCCESS : OP_FAILURE;
}

static inline int OP_xof_squeeze(void *out, uint32_t out_bytes, int async_next)
{
    return (sha3_xof_squeeze(out, out_bytes, async_next) == SHA3_OK)
         ? OP_SUCCESS : OP_FAILURE;
}

#else

int OP_hash(uint8_t alg, void *out, int out_len, const void *in, int in_len);
int OP_hash_init(uint8_t alg, void *state, int state_len);
int OP_hash_absorb(uint8_t alg, void *state, int state_len, const void *in, int in_len);
int OP_hash_squeeze(uint8_t alg, void *state, int state_len, void *out, int out_len);
int OP_xof_start(uint8_t alg, const void *prefix, uint32_t prefix_len,
                 uint32_t tail, uint32_t tail_len);
int OP_xof_squeeze(void *out, uint32_t out_bytes, int async_next);

#endif /* SHA3_HARDWARE_IMPL */

/* ==========================================================================
 * 二、槽位式 NTT 算子（6 原语）
 *   1. OP_ntt_init(cfg)
 *   2. OP_ntt_load(slot, src)
 *   3. OP_ntt_store(dst, slot)
 *   4. OP_ntt_op(op, slot_a, slot_b, slot_res, async)
 *      — 一元操作（NTT / INTT）slot_b 传 0；async = 0 同步等待，1 异步非阻塞
 *   5. OP_ntt_wait()
 *   6. OP_ntt_clear(num_slots)               — 0 表示清全片槽位
 * ========================================================================== */
typedef enum {
    OP_NTT_FWD  = 0,  /* 正向数论变换 (NTT) */
    OP_NTT_INV  = 1,  /* 逆向数论变换 (INTT) */
    OP_NTT_PWM7 = 2,  /* 7 层分段逐点乘 */
    OP_NTT_PWM8 = 3,  /* 8 层逐点乘 */
    OP_NTT_ADD  = 4,  /* 频域多项式加 */
    OP_NTT_SUB  = 5   /* 频域多项式减 */
} op_ntt_op_t;

#ifdef NTT_HARDWARE_IMPL

#include "ntt_ll_drv.h"

typedef ntt_ll_cfg_t op_ntt_cfg_t;

static inline int OP_ntt_init(const op_ntt_cfg_t *cfg)
{
    return (ntt_ll_init(cfg) == NTT_SUCCESS) ? OP_SUCCESS : OP_FAILURE;
}

static inline int OP_ntt_load(uint32_t slot, const void *src)
{
    return (ntt_ll_load(slot, src) == NTT_SUCCESS) ? OP_SUCCESS : OP_FAILURE;
}

static inline int OP_ntt_store(void *dst, uint32_t slot)
{
    return (ntt_ll_store(dst, slot) == NTT_SUCCESS) ? OP_SUCCESS : OP_FAILURE;
}

static inline int OP_ntt_op(op_ntt_op_t op, uint32_t slot_a,
                            uint32_t slot_b, uint32_t slot_res, int async)
{
    if (ntt_ll_start((uint32_t)op, slot_a, slot_b, slot_res) != NTT_SUCCESS) {
        return OP_FAILURE;
    }
    return async ? OP_SUCCESS
                 : ((ntt_ll_wait() == NTT_SUCCESS) ? OP_SUCCESS : OP_FAILURE);
}

static inline int OP_ntt_wait(void)
{
    return (ntt_ll_wait() == NTT_SUCCESS) ? OP_SUCCESS : OP_FAILURE;
}

static inline void OP_ntt_clear(uint32_t num_slots)
{
    ntt_ll_clear(num_slots);
}

#else

typedef struct {
    const uint32_t *omega;       /* 硬件旋转因子表指针（软实现忽略） */
    uint32_t        omega_words; /* 旋转因子表字数（32-bit 字） */
    uint32_t        mod_q;       /* 模数 q */
    uint16_t        degree;      /* 多项式阶数（256 / 512 / 1024） */
    uint8_t         layers;      /* 变换层数（5 / 6 / 7 / 8） */
    uint8_t         elem_bits;   /* 系数位宽（16 / 32） */
    uint8_t         param_d;     /* 硬件约简参数 D（8..16） */
} op_ntt_cfg_t;

int  OP_ntt_init(const op_ntt_cfg_t *cfg);
int  OP_ntt_load(uint32_t slot, const void *src);
int  OP_ntt_store(void *dst, uint32_t slot);
int  OP_ntt_op(op_ntt_op_t op, uint32_t slot_a, uint32_t slot_b, uint32_t slot_res, int async);
int  OP_ntt_wait(void);
void OP_ntt_clear(uint32_t num_slots);

#endif /* NTT_HARDWARE_IMPL */

/* ==========================================================================
 * 三、8×8 矩阵乘法算子（6 原语）
 *   1. OP_mat8x8_set_q(q)                    — q == 0 表示模 2^16
 *   2. OP_mat8x8_load(slot, src, stride)     — OP_MAT_A / OP_MAT_B / OP_MAT_B_T（连续块 stride 传 8）
 *   3. OP_mat8x8_load_row(slot, row, v0..v7) — 单行 8 元素直写 A/B（供压缩矩阵解包直写）
 *   4. OP_mat8x8_start()                     — 启动 8×8 矩阵乘（可与 CPU/SHAKE 重叠）
 *   5. OP_mat8x8_wait()                      — 等待计算完成（有界超时）
 *   6. OP_mat8x8_read_c_acc(dst, stride)     — 原地累加读出 C（连续块 stride 传 8）
 * ========================================================================== */
typedef enum {
    OP_MAT_A   = 0,  /* 装载左矩阵 A（行主序） */
    OP_MAT_B   = 1,  /* 装载右矩阵 B（行主序） */
    OP_MAT_B_T = 2   /* 装载右矩阵 B（输入列主序，直接按转置写入） */
} op_mat_slot_t;

#ifdef MAT_HARDWARE_IMPL

#include "mat_mul_driver.h"

static inline int OP_mat8x8_set_q(uint16_t q)
{
    return (mat_mul_set_q(q) == 0) ? OP_SUCCESS : OP_FAILURE;
}

static inline void OP_mat8x8_load(op_mat_slot_t slot, const uint16_t *src, size_t stride)
{
    if (slot == OP_MAT_A) {
        mat_mul_load_a(src, stride);
    } else if (slot == OP_MAT_B) {
        mat_mul_load_b(src, stride);
    } else {
        mat_mul_load_b_T(src, stride);
    }
}

static inline void OP_mat8x8_load_row(op_mat_slot_t slot, uint32_t row,
                                      uint16_t v0, uint16_t v1, uint16_t v2, uint16_t v3,
                                      uint16_t v4, uint16_t v5, uint16_t v6, uint16_t v7)
{
    if (slot == OP_MAT_A) {
        mat_mul_load_a_row(row, v0, v1, v2, v3, v4, v5, v6, v7);
    } else {
        mat_mul_load_b_row(row, v0, v1, v2, v3, v4, v5, v6, v7);
    }
}

static inline void OP_mat8x8_start(void)
{
    mat_mul_start_fast();
}

static inline int OP_mat8x8_wait(void)
{
    return (mat_mul_wait_done_fast() == 0) ? OP_SUCCESS : OP_FAILURE;
}

static inline void OP_mat8x8_read_c_acc(uint16_t *dst, size_t stride)
{
    mat_mul_read_c_acc(dst, stride);
}

#else

int  OP_mat8x8_set_q(uint16_t q);
void OP_mat8x8_load(op_mat_slot_t slot, const uint16_t *src, size_t stride);
void OP_mat8x8_load_row(op_mat_slot_t slot, uint32_t row,
                        uint16_t v0, uint16_t v1, uint16_t v2, uint16_t v3,
                        uint16_t v4, uint16_t v5, uint16_t v6, uint16_t v7);
void OP_mat8x8_start(void);
int  OP_mat8x8_wait(void);
void OP_mat8x8_read_c_acc(uint16_t *dst, size_t stride);

#endif /* MAT_HARDWARE_IMPL */

/* ==========================================================================
 * 四、随机数与浮点算子（保留既有正交接口）
 * ========================================================================== */
int OP_trng(void *buffer, int size);

typedef double op_fpr_t;
int OP_fpr_add(op_fpr_t a, op_fpr_t b, op_fpr_t *out);
int OP_fpr_sub(op_fpr_t a, op_fpr_t b, op_fpr_t *out);
int OP_fpr_mul(op_fpr_t a, op_fpr_t b, op_fpr_t *out);
int OP_fpr_div(op_fpr_t a, op_fpr_t b, op_fpr_t *out);
int OP_fpr_sqrt(op_fpr_t a, op_fpr_t *out);
int OP_fpr_lt(op_fpr_t a, op_fpr_t b, uint8_t *out);

#ifdef __cplusplus
}
#endif

#endif /* OPERATOR_INTERFACE_H */

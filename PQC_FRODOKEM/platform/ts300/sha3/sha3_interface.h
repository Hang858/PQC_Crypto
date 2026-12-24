#ifndef __SHA3_INTERFACE_H__
#define __SHA3_INTERFACE_H__

#include <stdint.h>

/* 算法标识常量（与 operator_interface.h 保持一致，驱动层不反向依赖上层头文件） */
#ifndef OP_ALG_SHAKE256
#define OP_ALG_SHAKE256 3
#endif
#ifndef OP_ALG_SHAKE128
#define OP_ALG_SHAKE128 4
#endif
#ifndef OP_ALG_SHA3_256
#define OP_ALG_SHA3_256 5
#endif
#ifndef OP_ALG_SHA3_384
#define OP_ALG_SHA3_384 6
#endif
#ifndef OP_ALG_SHA3_512
#define OP_ALG_SHA3_512 7
#endif
#ifndef OP_ALG_SHA3_224
#define OP_ALG_SHA3_224 8
#endif

typedef struct {
    uint8_t buf[200];
    uint8_t pos;
    uint8_t IS_FINALIZED;
} sha3_ctx_t;

/* 硬件哈希链安全等级寄存器位域常量 */
#define SEC_LVL_1             (0U << 8)
#define SEC_LVL_3             (1U << 8)
#define SEC_LVL_5             (2U << 8)
#define SEC_LVL_MASK          (3U << 8)

/* ==========================================================================
 * [驱动优化] 通用硬件 SHA3/SHAKE 精简 6 原语接口（完全算法无关）：
 *   1. 标准任意长度单包/流式 4 原语：sha3_hash / sha3_init / sha3_absorb / sha3_squeeze；
 *   2. 短输入直通 + 同步/异步流水 XOF 2 原语：sha3_xof_start / sha3_xof_squeeze，
 *      省去 200 B 上下文往返拷贝与重复查表，支持与 CPU 或其他硬件算子并发重叠；
 *   3. 全路径采用有界超时轮询（SHA3_POLL_SPINS），超时直接返回 SHA3_ERR_SRDONE。
 * ========================================================================== */
uint32_t sha3_hash(uint8_t alg, const uint8_t *input, uint32_t input_len,
                   uint8_t *output, uint32_t output_len);
uint32_t sha3_init(uint8_t alg, void *s, uint32_t s_len);
uint32_t sha3_absorb(uint8_t alg, void *s, uint32_t s_len,
                     const uint8_t *input, uint32_t input_len);
uint32_t sha3_squeeze(uint8_t alg, void *s, uint32_t s_len,
                      uint8_t *output, uint32_t output_len);

/* 统一短输入直通启动（prefix_len + tail_len < 速率块，默认异步）：
 *   - tail_len == 0 时支持任意 prefix_len（驱动自动处理末 1~3 字节）；
 *   - tail_len 为 1~3 时 prefix_len 须为 4 字节倍数，tail_word 携带小端尾字节（免栈拼接）；
 *   - 写完硬件 FIFO 即启动计算并返回，由 sha3_xof_squeeze 按需等待首块完成。 */
uint32_t sha3_xof_start(uint8_t alg, const void *prefix, uint32_t prefix_len,
                        uint32_t tail_word, uint32_t tail_len);

/* 统一同步/异步流水 XOF 挤出（非末次调用 out_bytes 须为速率块整数倍）：
 *   - 跨速率块自动续挤，4 字节对齐时 4 字展开直写 out；
 *   - async_next != 0 时读取完毕立即非阻塞触发下一块 Keccak 置换并返回。 */
uint32_t sha3_xof_squeeze(void *out, uint32_t out_bytes, int async_next);

#define SHA3_OK               0x55AAAA55U   /* Success */
#define SHA3_ERR_NULL_PTR     0xAA55A501U   /* Null pointer error */
#define SHA3_ERR_INVALID_LEN  0xAA55A502U   /* Invalid length */
#define SHA3_ERR_MALLOC_FAIL  0xAA55A503U   /* Memory allocation failed */
#define SHA3_ERR_LINK_COUNT   0xAA55A504U   /* Invalid link count */
#define SHA3_ERR_ARG          0xAA55A505U   /* ARG ERR */
#define SHA3_ERR_SRDONE       0xAA55A506U   /* ERR_SRDONE */

#endif /* __SHA3_INTERFACE_H__ */

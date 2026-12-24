#include "matrix.h"
#include "fips202.h"
#include "pack.h"
#include "parameters.h"
#include "malloc.h"
#include "util.h"
#include "operator_interface.h"
#include <stddef.h>
#include <string.h>

void mat_add(const uint16_t *lhs, const uint16_t *rhs, int len, uint16_t *out)
{
    for (int i = 0; i < len; i++) {
        out[i] = (uint16_t)((lhs[i] + rhs[i]) & SCLOUDPLUS_Q_MASK);
    }
}

void mat_sub(const uint16_t *lhs, const uint16_t *rhs, int len, uint16_t *out)
{
    for (int i = 0; i < len; i++) {
        out[i] = (uint16_t)((lhs[i] - rhs[i]) & SCLOUDPLUS_Q_MASK);
    }
}

/* Scloud+ 专属 10-bit 压缩矩阵（packed10）流式解包装载辅助：
 * 通过统一算子 OP_mat8x8_load_row(OP_MAT_A/OP_MAT_B, ...) 按行写入，
 * 硬件模式下静态内联零开销直写 MMIO，且核心层完全不接触寄存器地址。 */
static inline void scloud_load_5h(const uint8_t *src, uint16_t h[5])
{
    memcpy(h, src, 10U);
}

static inline void scloud_mat_load_a_packed10(const uint8_t *src, size_t packed_stride)
{
    for (uint32_t r = 0U; r < 8U; ++r, src += packed_stride) {
        uint16_t h[5];
        scloud_load_5h(src, h);
        uint32_t h0 = h[0], h1 = h[1], h2 = h[2], h3 = h[3], h4 = h[4];
        OP_mat8x8_load_row(OP_MAT_A, r,
            (uint16_t)(h0 & 0x3FFU),
            (uint16_t)(((h0 >> 10) | (h1 << 6)) & 0x3FFU),
            (uint16_t)((h1 >> 4) & 0x3FFU),
            (uint16_t)(((h1 >> 14) | (h2 << 2)) & 0x3FFU),
            (uint16_t)(((h2 >> 8) | (h3 << 8)) & 0x3FFU),
            (uint16_t)((h3 >> 2) & 0x3FFU),
            (uint16_t)(((h3 >> 12) | (h4 << 4)) & 0x3FFU),
            (uint16_t)(h4 >> 6));
    }
}

static inline void scloud_mat_load_a_packed10_and_save(const uint8_t *src, size_t packed_stride, uint16_t save[64])
{
    for (uint32_t r = 0U; r < 8U; ++r, src += packed_stride, save += 8U) {
        uint16_t h[5];
        scloud_load_5h(src, h);
        uint32_t h0 = h[0], h1 = h[1], h2 = h[2], h3 = h[3], h4 = h[4];
        uint16_t a0 = (uint16_t)(h0 & 0x3FFU);
        uint16_t a1 = (uint16_t)(((h0 >> 10) | (h1 << 6)) & 0x3FFU);
        uint16_t a2 = (uint16_t)((h1 >> 4) & 0x3FFU);
        uint16_t a3 = (uint16_t)(((h1 >> 14) | (h2 << 2)) & 0x3FFU);
        uint16_t a4 = (uint16_t)(((h2 >> 8) | (h3 << 8)) & 0x3FFU);
        uint16_t a5 = (uint16_t)((h3 >> 2) & 0x3FFU);
        uint16_t a6 = (uint16_t)(((h3 >> 12) | (h4 << 4)) & 0x3FFU);
        uint16_t a7 = (uint16_t)(h4 >> 6);
        OP_mat8x8_load_row(OP_MAT_A, r, a0, a1, a2, a3, a4, a5, a6, a7);
        save[0] = a0; save[1] = a1; save[2] = a2; save[3] = a3;
        save[4] = a4; save[5] = a5; save[6] = a6; save[7] = a7;
    }
}

static inline void scloud_mat_load_b_packed10(const uint8_t *src, size_t packed_stride)
{
    for (uint32_t r = 0U; r < 8U; ++r, src += packed_stride) {
        uint16_t h[5];
        scloud_load_5h(src, h);
        uint32_t h0 = h[0], h1 = h[1], h2 = h[2], h3 = h[3], h4 = h[4];
        OP_mat8x8_load_row(OP_MAT_B, r,
            (uint16_t)(h0 & 0x3FFU),
            (uint16_t)(((h0 >> 10) | (h1 << 6)) & 0x3FFU),
            (uint16_t)((h1 >> 4) & 0x3FFU),
            (uint16_t)(((h1 >> 14) | (h2 << 2)) & 0x3FFU),
            (uint16_t)(((h2 >> 8) | (h3 << 8)) & 0x3FFU),
            (uint16_t)((h3 >> 2) & 0x3FFU),
            (uint16_t)(((h3 >> 12) | (h4 << 4)) & 0x3FFU),
            (uint16_t)(h4 >> 6));
    }
}

static inline void scloud_mat_load_b_packed10_and_save_pairs(const uint8_t *src, size_t packed_stride, uint32_t save_pairs[32])
{
    for (uint32_t r = 0U; r < 8U; ++r, src += packed_stride, save_pairs += 4U) {
        uint16_t h[5];
        scloud_load_5h(src, h);
        uint32_t h0 = h[0], h1 = h[1], h2 = h[2], h3 = h[3], h4 = h[4];
        uint16_t a0 = (uint16_t)(h0 & 0x3FFU);
        uint16_t a1 = (uint16_t)(((h0 >> 10) | (h1 << 6)) & 0x3FFU);
        uint16_t a2 = (uint16_t)((h1 >> 4) & 0x3FFU);
        uint16_t a3 = (uint16_t)(((h1 >> 14) | (h2 << 2)) & 0x3FFU);
        uint16_t a4 = (uint16_t)(((h2 >> 8) | (h3 << 8)) & 0x3FFU);
        uint16_t a5 = (uint16_t)((h3 >> 2) & 0x3FFU);
        uint16_t a6 = (uint16_t)(((h3 >> 12) | (h4 << 4)) & 0x3FFU);
        uint16_t a7 = (uint16_t)(h4 >> 6);
        OP_mat8x8_load_row(OP_MAT_B, r, a0, a1, a2, a3, a4, a5, a6, a7);
        save_pairs[0] = (uint32_t)a0 | ((uint32_t)a1 << 16);
        save_pairs[1] = (uint32_t)a2 | ((uint32_t)a3 << 16);
        save_pairs[2] = (uint32_t)a4 | ((uint32_t)a5 << 16);
        save_pairs[3] = (uint32_t)a6 | ((uint32_t)a7 << 16);
    }
}

/* 异步预取下一组 packed10 矩阵 A 行：在 8x8 矩阵乘计算窗口内推进 1 个 SHAKE128 块（168 B）。 */
typedef struct {
    uint8_t *dst;
    uint32_t seed_words[5];
    uint32_t row_bytes;
    uint32_t base_row;
    uint32_t num_rows;
    uint32_t r;
    uint32_t off;
    int active;
    int err;
} scloud_a_async_t;

static inline void scloud_a_async_init_seed(scloud_a_async_t *g, const uint8_t *seedA)
{
    memcpy(g->seed_words, seedA, SCLOUDPLUS_SEEDA_BYTES);
    g->seed_words[4] = 0U;
    g->active = 0;
    g->err = 0;
}

static inline void scloud_a_async_begin(scloud_a_async_t *g,
                                        uint8_t *dst_packed,
                                        uint32_t base_row,
                                        uint32_t num_rows,
                                        uint32_t row_bytes)
{
    g->dst = dst_packed;
    g->row_bytes = row_bytes;
    g->base_row = base_row;
    g->num_rows = num_rows;
    g->r = 0U;
    g->off = 0U;
    g->err = 0;
    g->seed_words[4] = base_row;
    if (OP_xof_start(OP_ALG_SHAKE128, g->seed_words, sizeof(g->seed_words), 0U, 0U) != OP_SUCCESS) {
        g->err = 1;
        g->active = 0;
        return;
    }
    g->active = 1;
}

static inline void scloud_a_async_step(scloud_a_async_t *g)
{
    if (!g->active) {
        return;
    }
    uint32_t rem = g->row_bytes - g->off;
    int more_in_row = (rem > SHAKE128_RATE);
    uint32_t take = more_in_row ? SHAKE128_RATE : rem;
    uint8_t *out = g->dst + g->r * g->row_bytes + g->off;

    if (OP_xof_squeeze(out, take, more_in_row) != OP_SUCCESS) {
        g->err = 1;
        g->active = 0;
        return;
    }
    g->off += take;
    if (!more_in_row) {
        g->r++;
        g->off = 0U;
        if (g->r < g->num_rows) {
            g->seed_words[4] = g->base_row + g->r;
            if (OP_xof_start(OP_ALG_SHAKE128, g->seed_words, sizeof(g->seed_words), 0U, 0U) != OP_SUCCESS) {
                g->err = 1;
                g->active = 0;
            }
        } else {
            g->active = 0;
        }
    }
}

static inline int scloud_a_async_finish(scloud_a_async_t *g)
{
    while (g->active) {
        scloud_a_async_step(g);
    }
    return g->err ? -1 : 0;
}

static int scloud_gen_packed_strip_sync(uint8_t *dst_packed,
                                        uint32_t base_row,
                                        uint32_t num_rows,
                                        uint32_t row_bytes,
                                        const uint8_t *seedA)
{
    uint32_t seed_words[5];
    memcpy(seed_words, seedA, SCLOUDPLUS_SEEDA_BYTES);
    for (uint32_t r = 0U; r < num_rows; r++) {
        seed_words[4] = base_row + r;
        if (OP_xof_start(OP_ALG_SHAKE128, seed_words, sizeof(seed_words), 0U, 0U) != OP_SUCCESS ||
            OP_xof_squeeze(dst_packed + r * row_bytes, row_bytes, 0) != OP_SUCCESS) {
            return -1;
        }
    }
    return 0;
}

/* 恒时计算 A_tile(8x8) * S_tail(8x3)，累加到 b_tail[8][3]（与 512 周期硬件乘并发）。 */
static inline void acc_as_tail3(uint16_t b_tail[8][3],
                                const uint16_t a_tile[64],
                                const uint16_t *s8,
                                const uint16_t *s9,
                                const uint16_t *s10)
{
    uint32_t x0 = s8[0], x1 = s8[1], x2 = s8[2], x3 = s8[3];
    uint32_t x4 = s8[4], x5 = s8[5], x6 = s8[6], x7 = s8[7];
    for (uint32_t r = 0U; r < 8U; r++) {
        const uint16_t *a = a_tile + r * 8U;
        uint32_t acc = (uint32_t)b_tail[r][0];
        acc += a[0] * x0 + a[1] * x1 + a[2] * x2 + a[3] * x3;
        acc += a[4] * x4 + a[5] * x5 + a[6] * x6 + a[7] * x7;
        b_tail[r][0] = (uint16_t)acc;
    }

    x0 = s9[0]; x1 = s9[1]; x2 = s9[2]; x3 = s9[3];
    x4 = s9[4]; x5 = s9[5]; x6 = s9[6]; x7 = s9[7];
    for (uint32_t r = 0U; r < 8U; r++) {
        const uint16_t *a = a_tile + r * 8U;
        uint32_t acc = (uint32_t)b_tail[r][1];
        acc += a[0] * x0 + a[1] * x1 + a[2] * x2 + a[3] * x3;
        acc += a[4] * x4 + a[5] * x5 + a[6] * x6 + a[7] * x7;
        b_tail[r][1] = (uint16_t)acc;
    }

    x0 = s10[0]; x1 = s10[1]; x2 = s10[2]; x3 = s10[3];
    x4 = s10[4]; x5 = s10[5]; x6 = s10[6]; x7 = s10[7];
    for (uint32_t r = 0U; r < 8U; r++) {
        const uint16_t *a = a_tile + r * 8U;
        uint32_t acc = (uint32_t)b_tail[r][2];
        acc += a[0] * x0 + a[1] * x1 + a[2] * x2 + a[3] * x3;
        acc += a[4] * x4 + a[5] * x5 + a[6] * x6 + a[7] * x7;
        b_tail[r][2] = (uint16_t)acc;
    }
}

/* 恒时 2-lane SWAR 三元矩阵乘：S_tail(4x8, {-1,0,+1}) * A_tile(8x8, 10-bit) -> 累加到 C[8..11][j..j+7]。 */
typedef struct {
    uint32_t xm[4][8];
    uint32_t nz[4][8];
    uint32_t bias[4];
} sa_tail4_pre_t;

static inline void prepare_sa_tail4(sa_tail4_pre_t *pre, const uint16_t *S, size_t m, size_t i)
{
    for (uint32_t p = 0U; p < 4U; p++) {
        const uint16_t *sp = S + (size_t)(8U + p) * m + i;
        uint32_t neg_cnt = 0U;
        for (uint32_t r = 0U; r < 8U; r++) {
            uint32_t sv = (uint32_t)sp[r];
            uint32_t m_nz = 0U - (uint32_t)(((sv | (0U - sv)) >> 31) & 1U);
            uint32_t m_neg = 0U - (uint32_t)((sv >> 15) & 1U);
            pre->xm[p][r] = m_neg & 0x03FF03FFU;
            pre->nz[p][r] = m_nz;
            neg_cnt += (sv >> 15) & 1U;
        }
        pre->bias[p] = neg_cnt | (neg_cnt << 16);
    }
}

static inline void acc_sa_tail4(const sa_tail4_pre_t *pre,
                                const uint32_t a_pairs[32],
                                uint16_t *C_tail_base,
                                size_t n)
{
    for (uint32_t p = 0U; p < 4U; p++) {
        uint32_t acc0 = pre->bias[p];
        uint32_t acc1 = acc0;
        uint32_t acc2 = acc0;
        uint32_t acc3 = acc0;
        const uint32_t *xm = pre->xm[p];
        const uint32_t *nz = pre->nz[p];
        const uint32_t *ap = a_pairs;
        for (uint32_t r = 0U; r < 8U; r++, ap += 4U) {
            uint32_t x = xm[r];
            uint32_t m = nz[r];
            acc0 += (ap[0] ^ x) & m;
            acc1 += (ap[1] ^ x) & m;
            acc2 += (ap[2] ^ x) & m;
            acc3 += (ap[3] ^ x) & m;
        }
        uint16_t *dst = C_tail_base + (size_t)p * n;
        dst[0] = (uint16_t)(dst[0] + (acc0 & 0xFFFFU));
        dst[1] = (uint16_t)(dst[1] + (acc0 >> 16));
        dst[2] = (uint16_t)(dst[2] + (acc1 & 0xFFFFU));
        dst[3] = (uint16_t)(dst[3] + (acc1 >> 16));
        dst[4] = (uint16_t)(dst[4] + (acc2 & 0xFFFFU));
        dst[5] = (uint16_t)(dst[5] + (acc2 >> 16));
        dst[6] = (uint16_t)(dst[6] + (acc3 & 0xFFFFU));
        dst[7] = (uint16_t)(dst[7] + (acc3 >> 16));
    }
}

int mul_as_e(const uint8_t *seedA, const uint16_t *S, const uint16_t *E, uint16_t *B)
{
    const size_t m = SCLOUDPLUS_M;
    const size_t n = SCLOUDPLUS_N;
    const size_t nbar = SCLOUDPLUS_NBAR;
    const uint32_t row_bytes = SCLOUDPLUS_A_BYTES_PER_ROW;
    const int has_tail3 = (nbar == 11U);
    uint8_t *a_cur = NULL;
    uint8_t *a_next = NULL;
    uint32_t strip_rows = 16U;
    int dual_buf = 1;

    if (B != E) {
        memcpy(B, E, m * nbar * sizeof(uint16_t));
    }

    a_cur = (uint8_t *)malloc((size_t)16U * row_bytes);
    a_next = (uint8_t *)malloc((size_t)16U * row_bytes);
    if (a_cur == NULL || a_next == NULL) {
        free(a_cur);
        free(a_next);
        dual_buf = 0;
        strip_rows = 8U;
        a_cur = (uint8_t *)malloc((size_t)8U * row_bytes);
        a_next = NULL;
        if (a_cur == NULL) {
            return -1;
        }
    }

    OP_mat8x8_set_q(0U);

    if (dual_buf) {
        scloud_a_async_t async_a;
        scloud_a_async_init_seed(&async_a, seedA);
        if (scloud_gen_packed_strip_sync(a_cur, 0U, 16U, row_bytes, seedA) != 0) {
            free(a_cur);
            free(a_next);
            return -1;
        }

        for (size_t i = 0U; i < m; i += 16U) {
            uint16_t b_tail0[8][3];
            uint16_t b_tail1[8][3];
            uint16_t a_tile[64];

            if (i + 16U < m) {
                scloud_a_async_begin(&async_a, a_next, (uint32_t)(i + 16U), 16U, row_bytes);
            }
            if (has_tail3) {
                for (uint32_t r = 0U; r < 8U; r++) {
                    b_tail0[r][0] = B[(i + r) * nbar + 8U];
                    b_tail0[r][1] = B[(i + r) * nbar + 9U];
                    b_tail0[r][2] = B[(i + r) * nbar + 10U];
                    b_tail1[r][0] = B[(i + 8U + r) * nbar + 8U];
                    b_tail1[r][1] = B[(i + 8U + r) * nbar + 9U];
                    b_tail1[r][2] = B[(i + 8U + r) * nbar + 10U];
                }
            }

            for (size_t k = 0U, col_off = 0U; k < n; k += 8U, col_off += 10U) {
                /* 装载 S_tile(8x8) 至矩阵 B 槽位一次，服务上下两个 8 行条带 */
                OP_mat8x8_load(OP_MAT_B_T, S + k, n);

                /* 上半 8 行条带 */
                if (has_tail3) {
                    scloud_mat_load_a_packed10_and_save(a_cur + col_off, row_bytes, a_tile);
                } else {
                    scloud_mat_load_a_packed10(a_cur + col_off, row_bytes);
                }
                OP_mat8x8_start();
                scloud_a_async_step(&async_a);
                if (has_tail3) {
                    acc_as_tail3(b_tail0, a_tile, S + 8U * n + k, S + 9U * n + k, S + 10U * n + k);
                }
                if (OP_mat8x8_wait() != OP_SUCCESS) {
                    free(a_cur);
                    free(a_next);
                    return -1;
                }
                OP_mat8x8_read_c_acc(B + i * nbar, nbar);

                /* 下半 8 行条带：直接复用矩阵 B 槽位 */
                if (has_tail3) {
                    scloud_mat_load_a_packed10_and_save(a_cur + 8U * row_bytes + col_off, row_bytes, a_tile);
                } else {
                    scloud_mat_load_a_packed10(a_cur + 8U * row_bytes + col_off, row_bytes);
                }
                OP_mat8x8_start();
                scloud_a_async_step(&async_a);
                if (has_tail3) {
                    acc_as_tail3(b_tail1, a_tile, S + 8U * n + k, S + 9U * n + k, S + 10U * n + k);
                }
                if (OP_mat8x8_wait() != OP_SUCCESS) {
                    free(a_cur);
                    free(a_next);
                    return -1;
                }
                OP_mat8x8_read_c_acc(B + (i + 8U) * nbar, nbar);
            }

            if (has_tail3) {
                for (uint32_t r = 0U; r < 8U; r++) {
                    B[(i + r) * nbar + 8U]       = b_tail0[r][0];
                    B[(i + r) * nbar + 9U]       = b_tail0[r][1];
                    B[(i + r) * nbar + 10U]      = b_tail0[r][2];
                    B[(i + 8U + r) * nbar + 8U]  = b_tail1[r][0];
                    B[(i + 8U + r) * nbar + 9U]  = b_tail1[r][1];
                    B[(i + 8U + r) * nbar + 10U] = b_tail1[r][2];
                }
            }

            if (scloud_a_async_finish(&async_a) != 0) {
                free(a_cur);
                free(a_next);
                return -1;
            }
            {
                uint8_t *tmp = a_cur;
                a_cur = a_next;
                a_next = tmp;
            }
        }
        free(a_next);
    } else {
        for (size_t i = 0U; i < m; i += strip_rows) {
            uint16_t b_tail[8][3];
            uint16_t a_tile[64];
            if (scloud_gen_packed_strip_sync(a_cur, (uint32_t)i, 8U, row_bytes, seedA) != 0) {
                free(a_cur);
                return -1;
            }
            if (has_tail3) {
                for (uint32_t r = 0U; r < 8U; r++) {
                    b_tail[r][0] = B[(i + r) * nbar + 8U];
                    b_tail[r][1] = B[(i + r) * nbar + 9U];
                    b_tail[r][2] = B[(i + r) * nbar + 10U];
                }
            }
            for (size_t k = 0U, col_off = 0U; k < n; k += 8U, col_off += 10U) {
                OP_mat8x8_load(OP_MAT_B_T, S + k, n);
                if (has_tail3) {
                    scloud_mat_load_a_packed10_and_save(a_cur + col_off, row_bytes, a_tile);
                } else {
                    scloud_mat_load_a_packed10(a_cur + col_off, row_bytes);
                }
                OP_mat8x8_start();
                if (has_tail3) {
                    acc_as_tail3(b_tail, a_tile, S + 8U * n + k, S + 9U * n + k, S + 10U * n + k);
                }
                if (OP_mat8x8_wait() != OP_SUCCESS) {
                    free(a_cur);
                    return -1;
                }
                OP_mat8x8_read_c_acc(B + i * nbar, nbar);
            }
            if (has_tail3) {
                for (uint32_t r = 0U; r < 8U; r++) {
                    B[(i + r) * nbar + 8U]  = b_tail[r][0];
                    B[(i + r) * nbar + 9U]  = b_tail[r][1];
                    B[(i + r) * nbar + 10U] = b_tail[r][2];
                }
            }
        }
    }

    free(a_cur);
    return 0;
}

int mul_sa_e(const uint8_t *seedA, const uint16_t *S, const uint16_t *E, uint16_t *C)
{
    const size_t m = SCLOUDPLUS_M;
    const size_t n = SCLOUDPLUS_N;
    const size_t mbar = SCLOUDPLUS_MBAR;
    const uint32_t row_bytes = SCLOUDPLUS_A_BYTES_PER_ROW;
    const int has_tail4 = (mbar == 12U);
    uint8_t *a_cur = NULL;
    uint8_t *a_next = NULL;
    int dual_buf = 1;

    if (C != E) {
        memcpy(C, E, mbar * n * sizeof(uint16_t));
    }

    a_cur = (uint8_t *)malloc((size_t)8U * row_bytes);
    a_next = (uint8_t *)malloc((size_t)8U * row_bytes);
    if (a_cur == NULL || a_next == NULL) {
        free(a_cur);
        free(a_next);
        dual_buf = 0;
        a_cur = (uint8_t *)malloc((size_t)8U * row_bytes);
        a_next = NULL;
        if (a_cur == NULL) {
            return -1;
        }
    }

    OP_mat8x8_set_q(0U);

    {
        scloud_a_async_t async_a;
        scloud_a_async_init_seed(&async_a, seedA);
        if (dual_buf && scloud_gen_packed_strip_sync(a_cur, 0U, 8U, row_bytes, seedA) != 0) {
            free(a_cur);
            free(a_next);
            return -1;
        }

        for (size_t i = 0U; i < m; i += 8U) {
            sa_tail4_pre_t tail_pre;
            uint32_t a_pairs[32];

            if (dual_buf) {
                if (i + 8U < m) {
                    scloud_a_async_begin(&async_a, a_next, (uint32_t)(i + 8U), 8U, row_bytes);
                }
            } else if (scloud_gen_packed_strip_sync(a_cur, (uint32_t)i, 8U, row_bytes, seedA) != 0) {
                free(a_cur);
                return -1;
            }

            /* 装载 S'[0..7][i..i+7] 至矩阵 A 槽位一次，复用于整行列块 */
            OP_mat8x8_load(OP_MAT_A, S + i, m);
            if (has_tail4) {
                prepare_sa_tail4(&tail_pre, S, m, i);
            }

            for (size_t j = 0U, col_off = 0U; j < n; j += 8U, col_off += 10U) {
                if (has_tail4) {
                    scloud_mat_load_b_packed10_and_save_pairs(a_cur + col_off, row_bytes, a_pairs);
                } else {
                    scloud_mat_load_b_packed10(a_cur + col_off, row_bytes);
                }
                OP_mat8x8_start();
                if (dual_buf) {
                    scloud_a_async_step(&async_a);
                }
                if (has_tail4) {
                    acc_sa_tail4(&tail_pre, a_pairs, C + 8U * n + j, n);
                }
                if (OP_mat8x8_wait() != OP_SUCCESS) {
                    free(a_cur);
                    free(a_next);
                    return -1;
                }
                OP_mat8x8_read_c_acc(C + j, n);
            }

            if (dual_buf) {
                if (scloud_a_async_finish(&async_a) != 0) {
                    free(a_cur);
                    free(a_next);
                    return -1;
                }
                uint8_t *tmp = a_cur;
                a_cur = a_next;
                a_next = tmp;
            }
        }
    }

    free(a_cur);
    free(a_next);
    return 0;
}

int mul_sb_e(const uint16_t *S, const uint16_t *B, const uint16_t *E, uint16_t *out)
{
    const size_t m = SCLOUDPLUS_M;
    const size_t mbar = SCLOUDPLUS_MBAR;
    const size_t nbar = SCLOUDPLUS_NBAR;

    if (out != E) {
        memcpy(out, E, mbar * nbar * sizeof(uint16_t));
    }

    OP_mat8x8_set_q(0U);

    for (size_t k = 0U; k < m; k += 8U) {
        OP_mat8x8_load(OP_MAT_A, S + k, m);
        OP_mat8x8_load(OP_MAT_B, B + k * nbar, nbar);
        OP_mat8x8_start();

        if (nbar > 8U) {
            for (size_t i = 0U; i < 8U; i++) {
                const uint16_t *s_row = S + i * m + k;
                uint32_t a8 = out[i * nbar + 8U];
                uint32_t a9 = out[i * nbar + 9U];
                uint32_t a10 = out[i * nbar + 10U];
                for (size_t t = 0U; t < 8U; t++) {
                    uint32_t sv = s_row[t];
                    const uint16_t *br = B + (k + t) * nbar + 8U;
                    a8 += sv * br[0];
                    a9 += sv * br[1];
                    a10 += sv * br[2];
                }
                out[i * nbar + 8U] = (uint16_t)a8;
                out[i * nbar + 9U] = (uint16_t)a9;
                out[i * nbar + 10U] = (uint16_t)a10;
            }
        }
        if (mbar > 8U) {
            for (size_t i = 8U; i < mbar; i++) {
                const uint16_t *s_row = S + i * m + k;
                uint16_t *o_row = out + i * nbar;
                for (size_t t = 0U; t < 8U; t++) {
                    uint32_t sv = s_row[t];
                    const uint16_t *br = B + (k + t) * nbar;
                    for (size_t j = 0U; j < nbar; j++) {
                        o_row[j] = (uint16_t)(o_row[j] + sv * br[j]);
                    }
                }
            }
        }

        if (OP_mat8x8_wait() != OP_SUCCESS) {
            return -1;
        }
        OP_mat8x8_read_c_acc(out, nbar);
    }
    return 0;
}

int mul_cs(const uint16_t *C, const uint16_t *S, uint16_t *out)
{
    const size_t n = SCLOUDPLUS_N;
    const size_t mbar = SCLOUDPLUS_MBAR;
    const size_t nbar = SCLOUDPLUS_NBAR;

    memset(out, 0, mbar * nbar * sizeof(uint16_t));
    OP_mat8x8_set_q(0U);

    for (size_t k = 0U; k < n; k += 8U) {
        OP_mat8x8_load(OP_MAT_A, C + k, n);
        OP_mat8x8_load(OP_MAT_B_T, S + k, n);
        OP_mat8x8_start();

        if (nbar > 8U) {
            for (size_t i = 0U; i < 8U; i++) {
                const uint16_t *c_row = C + i * n + k;
                for (size_t j = 8U; j < nbar; j++) {
                    const uint16_t *s_col = S + j * n + k;
                    uint32_t acc = out[i * nbar + j];
                    acc += (uint32_t)c_row[0] * s_col[0] + (uint32_t)c_row[1] * s_col[1] +
                           (uint32_t)c_row[2] * s_col[2] + (uint32_t)c_row[3] * s_col[3] +
                           (uint32_t)c_row[4] * s_col[4] + (uint32_t)c_row[5] * s_col[5] +
                           (uint32_t)c_row[6] * s_col[6] + (uint32_t)c_row[7] * s_col[7];
                    out[i * nbar + j] = (uint16_t)acc;
                }
            }
        }
        if (mbar > 8U) {
            for (size_t i = 8U; i < mbar; i++) {
                const uint16_t *c_row = C + i * n + k;
                for (size_t j = 0U; j < nbar; j++) {
                    const uint16_t *s_col = S + j * n + k;
                    uint32_t acc = out[i * nbar + j];
                    acc += (uint32_t)c_row[0] * s_col[0] + (uint32_t)c_row[1] * s_col[1] +
                           (uint32_t)c_row[2] * s_col[2] + (uint32_t)c_row[3] * s_col[3] +
                           (uint32_t)c_row[4] * s_col[4] + (uint32_t)c_row[5] * s_col[5] +
                           (uint32_t)c_row[6] * s_col[6] + (uint32_t)c_row[7] * s_col[7];
                    out[i * nbar + j] = (uint16_t)acc;
                }
            }
        }

        if (OP_mat8x8_wait() != OP_SUCCESS) {
            return -1;
        }
        OP_mat8x8_read_c_acc(out, nbar);
    }
    return 0;
}

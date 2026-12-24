/********************************************************************************************
* FrodoKEM: Learning with Errors Key Encapsulation
*
* Abstract: matrix arithmetic functions used by the KEM (unified OP_* v2 implementation)
*********************************************************************************************/
#include "frodo_macrify.h"
#include "operator_interface.h"
#include "fips202.h"
#include "malloc.h"
#include "memops.h"


static int frodo_gen_a_strip_sync(uint16_t *a_rows,
                                  int base_row,
                                  const uint8_t *seed_A)
{
    const size_t row_bytes = (size_t)PARAMS_N * sizeof(uint16_t);
    uint32_t seed_words[5];
    uint8_t *seed_buf = (uint8_t *)seed_words;

    memcpy(seed_buf + 2, seed_A, BYTES_SEED_A);
    for (int r = 0; r < 8; r++) {
        uint16_t row_idx = (uint16_t)(base_row + r);
        seed_buf[0] = (uint8_t)(row_idx & 0xFFU);
        seed_buf[1] = (uint8_t)(row_idx >> 8);
        if (OP_xof_start(OP_ALG_SHAKE128, seed_buf, 2U + BYTES_SEED_A, 0U, 0U) != OP_SUCCESS ||
            OP_xof_squeeze(&a_rows[(size_t)r * PARAMS_N], (uint32_t)row_bytes, 0) != OP_SUCCESS) {
            return 0;
        }
#if !FRODO_LITTLE_ENDIAN
        {
            uint8_t *rb = (uint8_t *)&a_rows[(size_t)r * PARAMS_N];
            for (int c = 0; c < PARAMS_N; c++) {
                a_rows[(size_t)r * PARAMS_N + c] =
                    (uint16_t)(rb[2 * c] | ((uint16_t)rb[2 * c + 1] << 8));
            }
        }
#endif
    }
    return 1;
}

/* 异步预取下一组矩阵 A 行：在 8x8 矩阵乘计算窗口内推进 1 个 SHAKE128 块（168 B）。
 * 硬件模式下与 512 周期矩阵乘并发重叠；软件模式下自动退化为顺序挤出，语义完全一致。 */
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
} frodo_a_async_t;

static inline void frodo_a_async_init_seed(frodo_a_async_t *g, const uint8_t *seed_A)
{
    uint8_t *sb = (uint8_t *)g->seed_words;
    memcpy(sb + 2, seed_A, BYTES_SEED_A);
    g->active = 0;
    g->err = 0;
}

static inline void frodo_a_async_begin(frodo_a_async_t *g,
                                       uint16_t *dst_rows,
                                       uint32_t base_row,
                                       uint32_t num_rows,
                                       uint32_t row_bytes)
{
    uint8_t *sb = (uint8_t *)g->seed_words;
    g->dst = (uint8_t *)dst_rows;
    g->row_bytes = row_bytes;
    g->base_row = base_row;
    g->num_rows = num_rows;
    g->r = 0U;
    g->off = 0U;
    g->err = 0;
    sb[0] = (uint8_t)(base_row & 0xFFU);
    sb[1] = (uint8_t)(base_row >> 8);
    if (OP_xof_start(OP_ALG_SHAKE128, sb, 2U + BYTES_SEED_A, 0U, 0U) != OP_SUCCESS) {
        g->err = 1;
        g->active = 0;
        return;
    }
    g->active = 1;
}

static inline void frodo_a_async_step(frodo_a_async_t *g)
{
    if (!g->active) {
        return;
    }
    uint32_t rem = g->row_bytes - g->off;
    int more_in_row = (rem > 168U);
    uint32_t take = more_in_row ? 168U : rem;
    uint8_t *out = g->dst + g->r * g->row_bytes + g->off;

    if (OP_xof_squeeze(out, take, more_in_row) != OP_SUCCESS) {
        g->err = 1;
        g->active = 0;
        return;
    }
    g->off += take;
    if (!more_in_row) {
#if !FRODO_LITTLE_ENDIAN
        {
            uint8_t *rb = g->dst + g->r * g->row_bytes;
            uint16_t *row16 = (uint16_t *)(void *)rb;
            uint32_t ncols = g->row_bytes >> 1;
            for (uint32_t c = 0U; c < ncols; ++c) {
                row16[c] = (uint16_t)(rb[2U * c] | ((uint16_t)rb[2U * c + 1U] << 8));
            }
        }
#endif
        g->r++;
        g->off = 0U;
        if (g->r < g->num_rows) {
            uint8_t *sb = (uint8_t *)g->seed_words;
            uint32_t row_idx = g->base_row + g->r;
            sb[0] = (uint8_t)(row_idx & 0xFFU);
            sb[1] = (uint8_t)(row_idx >> 8);
            if (OP_xof_start(OP_ALG_SHAKE128, sb, 2U + BYTES_SEED_A, 0U, 0U) != OP_SUCCESS) {
                g->err = 1;
                g->active = 0;
            }
        } else {
            g->active = 0;
        }
    }
}

static inline int frodo_a_async_finish(frodo_a_async_t *g)
{
    while (g->active) {
        frodo_a_async_step(g);
    }
    return g->err ? 0 : 1;
}


int frodo_mul_add_as_plus_e(uint16_t *out, const uint16_t *s, const uint16_t *e, const uint8_t *seed_A)
{ // Generate-and-multiply: generate matrix A (N x N) row-wise, multiply by s on the right.
  // Inputs: s, e (N x N_BAR)
  // Output: out = A*s + e (N x N_BAR)
    int i, j;
    const size_t strip_elems = (size_t)8 * PARAMS_N;
    const size_t strip_bytes = strip_elems * sizeof(uint16_t);
    uint16_t *a_rows;

    memcpy(out, e, (size_t)PARAMS_N * PARAMS_NBAR * sizeof(uint16_t));

    a_rows = malloc(strip_bytes);
    if (a_rows == NULL) {
        return 0;
    }

    OP_mat8x8_set_q((uint16_t)PARAMS_Q);
    for (i = 0; i < PARAMS_N; i += 8) {
        uint16_t *acc_ptr = &out[(size_t)i * PARAMS_NBAR];
        if (!frodo_gen_a_strip_sync(a_rows, i, seed_A)) {
            clear_bytes((uint8_t *)a_rows, strip_bytes);
            free(a_rows);
            return 0;
        }
        for (j = 0; j < PARAMS_N; j += 8) {
            OP_mat8x8_load(OP_MAT_A, a_rows + j, (size_t)PARAMS_N);
            OP_mat8x8_load(OP_MAT_B_T, s + j, (size_t)PARAMS_N);
            OP_mat8x8_start();
            if (OP_mat8x8_wait() != OP_SUCCESS) {
                clear_bytes((uint8_t *)a_rows, strip_bytes);
                free(a_rows);
                return 0;
            }
            OP_mat8x8_read_c_acc(acc_ptr, 8U);
        }
    }

    clear_bytes((uint8_t *)a_rows, strip_bytes);
    free(a_rows);
    return 1;
}


int frodo_mul_add_sa_plus_e(uint16_t *out, const uint16_t *s, const uint8_t *seed_A)
{ // Generate-and-multiply: generate matrix A (N x N) row-strip wise, multiply by s' on the left.
  // Inputs: s' (N_BAR x N); out must already contain the error e' (N_BAR x N)
  // Output: out = s'*A + e' (N_BAR x N), accumulated in place
    int i, q_block;
    const size_t strip_elems = (size_t)8 * PARAMS_N;
    const size_t strip_bytes = strip_elems * sizeof(uint16_t);
    size_t a_buf_bytes = strip_bytes;
    int double_buf = 0;
    uint16_t *a_buf = NULL;
    uint16_t *cur_rows, *next_rows;
    frodo_a_async_t a_gen;

    if (BYTES_SEED_A == 16) {
        a_buf = malloc(strip_bytes * 2U);
        if (a_buf != NULL) {
            double_buf = 1;
            a_buf_bytes = strip_bytes * 2U;
        }
    }
    if (a_buf == NULL) {
        a_buf = malloc(strip_bytes);
        if (a_buf == NULL) {
            return 0;
        }
    }

    cur_rows = a_buf;
    next_rows = double_buf ? (a_buf + strip_elems) : NULL;
    frodo_a_async_init_seed(&a_gen, seed_A);
    if (double_buf && !frodo_gen_a_strip_sync(cur_rows, 0, seed_A)) {
        clear_bytes((uint8_t *)a_buf, a_buf_bytes);
        free(a_buf);
        return 0;
    }

    OP_mat8x8_set_q((uint16_t)PARAMS_Q);
    for (i = 0; i < PARAMS_N; i += 8) {
        if (!double_buf) {
            if (!frodo_gen_a_strip_sync(cur_rows, i, seed_A)) {
                clear_bytes((uint8_t *)a_buf, a_buf_bytes);
                free(a_buf);
                return 0;
            }
        } else if (i + 8 < PARAMS_N) {
            frodo_a_async_begin(&a_gen, next_rows, (uint32_t)(i + 8), 8U,
                                (uint32_t)(PARAMS_N * sizeof(uint16_t)));
        }

        /* s'[0..7][i..i+7] 装载入矩阵 A 槽位后在整个 q_block 循环中常驻复用 */
        OP_mat8x8_load(OP_MAT_A, s + i, (size_t)PARAMS_N);

        for (q_block = 0; q_block < PARAMS_N; q_block += 8) {
            OP_mat8x8_load(OP_MAT_B, cur_rows + q_block, (size_t)PARAMS_N);
            OP_mat8x8_start();
            if (double_buf) {
                frodo_a_async_step(&a_gen);
            }
            if (OP_mat8x8_wait() != OP_SUCCESS) {
                clear_bytes((uint8_t *)a_buf, a_buf_bytes);
                free(a_buf);
                return 0;
            }
            OP_mat8x8_read_c_acc(out + q_block, (size_t)PARAMS_N);
        }

        if (double_buf && i + 8 < PARAMS_N) {
            if (!frodo_a_async_finish(&a_gen)) {
                clear_bytes((uint8_t *)a_buf, a_buf_bytes);
                free(a_buf);
                return 0;
            }
            uint16_t *tmp = cur_rows;
            cur_rows = next_rows;
            next_rows = tmp;
        }
    }

    clear_bytes((uint8_t *)a_buf, a_buf_bytes);
    free(a_buf);
    return 1;
}


int frodo_mul_add_sa_plus_packed_e(uint8_t *out_packed, const uint16_t *s, const uint8_t *seed_A)
{ // out_packed initially contains packed e'. It is overwritten with packed s'*A + e'.
    int i, q_block;
    const size_t group_bytes = (size_t)PARAMS_NBAR * PARAMS_LOGQ / 8;
    const size_t row_stride = (size_t)(PARAMS_N / 8) * group_bytes;
    uint16_t *a_rows = malloc((size_t)8 * PARAMS_N * sizeof(*a_rows));

    if (a_rows == NULL) {
        return 0;
    }

    OP_mat8x8_set_q((uint16_t)PARAMS_Q);
    for (i = 0; i < PARAMS_N; i += 8) {
        if (!frodo_gen_a_strip_sync(a_rows, i, seed_A)) {
            clear_bytes((uint8_t *)a_rows, (size_t)8 * PARAMS_N * sizeof(*a_rows));
            free(a_rows);
            return 0;
        }
        OP_mat8x8_load(OP_MAT_A, s + i, (size_t)PARAMS_N);

        for (q_block = 0; q_block < PARAMS_N; q_block += 8) {
            uint16_t out_tile[8][8];
            int g = q_block / 8;

            OP_mat8x8_load(OP_MAT_B, a_rows + q_block, (size_t)PARAMS_N);
            OP_mat8x8_start();
            for (int r = 0; r < PARAMS_NBAR; r++) {
                uint8_t *packed_row = out_packed + (size_t)r * row_stride + (size_t)g * group_bytes;
                frodo_unpack(&out_tile[r][0], PARAMS_NBAR, packed_row, group_bytes, PARAMS_LOGQ);
            }
            if (OP_mat8x8_wait() != OP_SUCCESS) {
                clear_bytes((uint8_t *)a_rows, (size_t)8 * PARAMS_N * sizeof(*a_rows));
                free(a_rows);
                return 0;
            }
            OP_mat8x8_read_c_acc((uint16_t *)out_tile, 8U);

            for (int r = 0; r < PARAMS_NBAR; r++) {
                uint8_t *packed_row = out_packed + (size_t)r * row_stride + (size_t)g * group_bytes;
                frodo_pack(packed_row, group_bytes, &out_tile[r][0], PARAMS_NBAR, PARAMS_LOGQ);
            }
        }
    }

    clear_bytes((uint8_t *)a_rows, (size_t)8 * PARAMS_N * sizeof(*a_rows));
    free(a_rows);
    return 1;
}


void frodo_mul_bs(uint16_t *out, const uint16_t *b, const uint16_t *s)
{ // Multiply by s on the right
  // Inputs: b (N_BAR x N), s (N x N_BAR)
  // Output: out = b*s (N_BAR x N_BAR)
    int block, i;

    memset(out, 0, PARAMS_NBAR * PARAMS_NBAR * sizeof(uint16_t));
    OP_mat8x8_set_q((uint16_t)PARAMS_Q);
    for (block = 0; block < PARAMS_N; block += 8) {
        OP_mat8x8_load(OP_MAT_A, b + block, (size_t)PARAMS_N);
        OP_mat8x8_load(OP_MAT_B_T, s + block, (size_t)PARAMS_N);
        OP_mat8x8_start();
        if (OP_mat8x8_wait() != OP_SUCCESS) {
            return;
        }
        OP_mat8x8_read_c_acc(out, 8U);
    }
    for (i = 0; i < PARAMS_NBAR * PARAMS_NBAR; i++) {
        out[i] = (uint16_t)(out[i] & ((1 << PARAMS_LOGQ) - 1));
    }
}


void frodo_mul_add_sb_plus_e(uint16_t *out, const uint8_t *b_packed, const uint16_t *s, const uint16_t *e)
{ // Multiply by s on the left
  // Inputs: b_packed = packed B (N x N_BAR), s (N_BAR x N), e (N_BAR x N_BAR)
  // Output: out = s*b + e (N_BAR x N_BAR)
    int block, i;
    const size_t row_bytes = (size_t)PARAMS_NBAR * PARAMS_LOGQ / 8;

    memcpy(out, e, PARAMS_NBAR * PARAMS_NBAR * sizeof(uint16_t));
    OP_mat8x8_set_q((uint16_t)PARAMS_Q);
    for (block = 0; block < PARAMS_N; block += 8) {
        uint16_t btile[8 * FRODOKEM_NBAR];
        frodo_unpack(btile, 8 * PARAMS_NBAR, b_packed + (size_t)block * row_bytes,
                     8 * row_bytes, PARAMS_LOGQ);
        OP_mat8x8_load(OP_MAT_A, s + block, (size_t)PARAMS_N);
        OP_mat8x8_load(OP_MAT_B, btile, 8U);
        OP_mat8x8_start();
        if (OP_mat8x8_wait() != OP_SUCCESS) {
            return;
        }
        OP_mat8x8_read_c_acc(out, 8U);
    }
    for (i = 0; i < PARAMS_NBAR * PARAMS_NBAR; i++) {
        out[i] = (uint16_t)(out[i] & ((1 << PARAMS_LOGQ) - 1));
    }
}


void frodo_add(uint16_t *out, const uint16_t *a, const uint16_t *b)
{ // Add a and b
  // Inputs: a, b (N_BAR x N_BAR)
  // Output: c = a + b
    for (int i = 0; i < (PARAMS_NBAR * PARAMS_NBAR); i++) {
        out[i] = (a[i] + b[i]) & ((1 << PARAMS_LOGQ) - 1);
    }
}


void frodo_sub(uint16_t *out, const uint16_t *a, const uint16_t *b)
{ // Subtract a and b
  // Inputs: a, b (N_BAR x N_BAR)
  // Output: c = a - b
    for (int i = 0; i < (PARAMS_NBAR * PARAMS_NBAR); i++) {
        out[i] = (a[i] - b[i]) & ((1 << PARAMS_LOGQ) - 1);
    }
}


void frodo_key_encode(uint16_t *out, const uint16_t *in)
{ // Encoding
    unsigned int i, j, npieces_word = 8;
    unsigned int nwords = (PARAMS_NBAR * PARAMS_NBAR) / 8;
    uint64_t temp, mask = ((uint64_t)1 << PARAMS_EXTRACTED_BITS) - 1;
    uint16_t *pos = out;

    for (i = 0; i < nwords; i++) {
        temp = 0;
        for (j = 0; j < PARAMS_EXTRACTED_BITS; j++)
            temp |= ((uint64_t)((uint8_t *)in)[i * PARAMS_EXTRACTED_BITS + j]) << (8 * j);
        for (j = 0; j < npieces_word; j++) {
            *pos = (uint16_t)((temp & mask) << (PARAMS_LOGQ - PARAMS_EXTRACTED_BITS));
            temp >>= PARAMS_EXTRACTED_BITS;
            pos++;
        }
    }
}


void frodo_key_decode(uint16_t *out, const uint16_t *in)
{ // Decoding
    unsigned int i, j, index = 0, npieces_word = 8;
    unsigned int nwords = (PARAMS_NBAR * PARAMS_NBAR) / 8;
    uint16_t temp, maskex = ((uint16_t)1 << PARAMS_EXTRACTED_BITS) - 1;
    uint16_t maskq = ((uint16_t)1 << PARAMS_LOGQ) - 1;
    uint8_t *pos = (uint8_t *)out;
    uint64_t templong;

    for (i = 0; i < nwords; i++) {
        templong = 0;
        for (j = 0; j < npieces_word; j++) {
            temp = ((in[index] & maskq) + (1 << (PARAMS_LOGQ - PARAMS_EXTRACTED_BITS - 1)))
                 >> (PARAMS_LOGQ - PARAMS_EXTRACTED_BITS);
            templong |= ((uint64_t)(temp & maskex)) << (PARAMS_EXTRACTED_BITS * j);
            index++;
        }
        for (j = 0; j < PARAMS_EXTRACTED_BITS; j++)
            pos[i * PARAMS_EXTRACTED_BITS + j] = (templong >> (8 * j)) & 0xFF;
    }
}


int frodo_mul_add_sa_tile(uint16_t out_tile[8][8],
                          const uint16_t *s,
                          const uint8_t *seed_A,
                          int col_block,
                          uint64_t hash_state[FRODO_SHA3_STATE_U64],
                          uint8_t *discard,
                          size_t discard_len)
{ // Low-memory column-tiled variant: compute one 8-column tile of s x A + e.
    int i_block;
    uint8_t seed_A_separated[2 + BYTES_SEED_A];

    memcpy(&seed_A_separated[2], seed_A, BYTES_SEED_A);
    if (hash_state == NULL || discard == NULL || discard_len == 0) {
        return 0;
    }

    OP_mat8x8_set_q((uint16_t)PARAMS_Q);
    for (i_block = 0; i_block < PARAMS_N; i_block += 8) {
        uint16_t y[8][8];

        OP_mat8x8_load(OP_MAT_A, s + i_block, (size_t)PARAMS_N);

        for (int r = 0; r < 8; r++) {
            uint16_t row_idx = (uint16_t)(i_block + r);
            seed_A_separated[0] = (uint8_t)(row_idx & 0xFFU);
            seed_A_separated[1] = (uint8_t)(row_idx >> 8);
            OP_hash_init(OP_ALG_SHAKE128, hash_state,
                         (int)(FRODO_SHA3_STATE_U64 * sizeof(*hash_state)));
            OP_hash_absorb(OP_ALG_SHAKE128, hash_state,
                           (int)(FRODO_SHA3_STATE_U64 * sizeof(*hash_state)),
                           seed_A_separated, 2 + BYTES_SEED_A);

            size_t skip_bytes = (size_t)col_block * sizeof(uint16_t);
            while (skip_bytes > 0) {
                size_t n = (skip_bytes > discard_len) ? discard_len : skip_bytes;
                OP_hash_squeeze(OP_ALG_SHAKE128, hash_state,
                                (int)(FRODO_SHA3_STATE_U64 * sizeof(*hash_state)),
                                discard, (int)n);
                skip_bytes -= n;
            }
            uint8_t abuf[16];
            OP_hash_squeeze(OP_ALG_SHAKE128, hash_state,
                            (int)(FRODO_SHA3_STATE_U64 * sizeof(*hash_state)),
                            abuf, (int)sizeof(abuf));
            for (int c = 0; c < 8; c++) {
                y[r][c] = (uint16_t)(abuf[2 * c] | ((uint16_t)abuf[2 * c + 1] << 8));
            }
        }

        OP_mat8x8_load(OP_MAT_B, (const uint16_t *)y, 8U);
        OP_mat8x8_start();
        if (OP_mat8x8_wait() != OP_SUCCESS) {
            return 0;
        }
        OP_mat8x8_read_c_acc((uint16_t *)out_tile, 8U);
    }

    return 1;
}


int frodo_pack_e_from_state(uint8_t *pk_b,
                            uint64_t e_st[FRODO_SHA3_STATE_U64],
                            uint8_t shake_alg)
{ // Consume the post-S SHAKE stream, sample E row-block by row-block,
  // and store E packed in pk_b. pk_b is later overwritten with final B.
    int i_block;
    const size_t row_bytes = (size_t)PARAMS_NBAR * PARAMS_LOGQ / 8;

    for (i_block = 0; i_block < PARAMS_N; i_block += 8) {
        uint16_t e_tile[64];
        OP_hash_squeeze(shake_alg, e_st, (int)(FRODO_SHA3_STATE_U64 * sizeof(uint64_t)),
                        (uint8_t *)e_tile, (int)(8 * PARAMS_NBAR * sizeof(uint16_t)));
#if !FRODO_LITTLE_ENDIAN
        for (int k = 0; k < 8 * PARAMS_NBAR; k++) {
            e_tile[k] = LE_TO_UINT16(e_tile[k]);
        }
#endif
        frodo_sample_n(e_tile, (size_t)(8 * PARAMS_NBAR));

        frodo_pack(pk_b + (size_t)i_block * row_bytes,
                   row_bytes * 8,
                   e_tile, 8 * PARAMS_NBAR, PARAMS_LOGQ);
    }

    return 1;
}


static inline void frodo_load_sk_s_tile(const uint8_t *sk_S, int j_block, int sk_S_fast)
{
    if (sk_S_fast) {
        OP_mat8x8_load(OP_MAT_B_T, ((const uint16_t *)(const void *)sk_S) + j_block, (size_t)PARAMS_N);
    } else {
        uint16_t S_tile[8][8];
        for (int c = 0; c < 8; c++) {
            const uint8_t *sp = sk_S + ((size_t)c * PARAMS_N + (size_t)j_block) * 2U;
            for (int r = 0; r < 8; r++) {
                S_tile[r][c] = (uint16_t)(sp[2 * r] | ((uint16_t)sp[2 * r + 1] << 8));
            }
        }
        OP_mat8x8_load(OP_MAT_B, (const uint16_t *)S_tile, 8U);
    }
}

int frodo_mul_add_as_plus_packed_e_from_sk(uint8_t *pk_b,
                                           const uint8_t *sk_S,
                                           const uint8_t *seed_A)
{ // Low-memory keypair variant: E is already packed in pk_b.
  // Generates A in dual 16-row or single 8-row strips with async SHAKE128 prefetch
  // overlapped against OP_mat8x8, then packs final B back into pk_b.
    int i_block, j_block;
    const size_t row_bytes = (size_t)PARAMS_NBAR * PARAMS_LOGQ / 8;
    const size_t strip_elems = (size_t)8 * PARAMS_N;
    const size_t strip_bytes = strip_elems * sizeof(uint16_t);
    const int sk_S_fast = (FRODO_LITTLE_ENDIAN != 0) && (((uintptr_t)sk_S & 1U) == 0U);
    size_t a_buf_bytes = strip_bytes;
    int dual_strip = 0;
    int double_buf = 0;
    uint16_t *a_buf = NULL;

    /* 优先双条带(16行) + 双缓冲异步预取：每次将 S_tile 装载入矩阵 B 槽位一次，
     * 即可连续供两组 8 行矩阵 A 复用，矩阵 B 装载次数减半。 */
    if (BYTES_SEED_A == 16 && (PARAMS_N & 15) == 0) {
        a_buf = malloc(strip_bytes * 4U);
        if (a_buf != NULL) {
            dual_strip = 1;
            double_buf = 1;
            a_buf_bytes = strip_bytes * 4U;
        }
    }
    if (a_buf == NULL && BYTES_SEED_A == 16) {
        a_buf = malloc(strip_bytes * 2U);
        if (a_buf != NULL) {
            double_buf = 1;
            a_buf_bytes = strip_bytes * 2U;
        }
    }
    if (a_buf == NULL) {
        a_buf = malloc(strip_bytes);
        if (a_buf == NULL) {
            return 0;
        }
    }

    OP_mat8x8_set_q((uint16_t)PARAMS_Q);

    if (dual_strip) {
        uint16_t *cur_pair = a_buf;
        uint16_t *next_pair = a_buf + strip_elems * 2U;
        frodo_a_async_t a_gen;
        frodo_a_async_init_seed(&a_gen, seed_A);
        if (!frodo_gen_a_strip_sync(cur_pair, 0, seed_A) ||
            !frodo_gen_a_strip_sync(cur_pair + strip_elems, 8, seed_A)) {
            clear_bytes((uint8_t *)a_buf, a_buf_bytes);
            free(a_buf);
            return 0;
        }

        for (i_block = 0; i_block < PARAMS_N; i_block += 16) {
            uint16_t B_acc0[8][8];
            uint16_t B_acc1[8][8];
            uint16_t *cur0 = cur_pair;
            uint16_t *cur1 = cur_pair + strip_elems;

            frodo_unpack((uint16_t *)B_acc0, 8 * PARAMS_NBAR,
                         pk_b + (size_t)i_block * row_bytes,
                         row_bytes * 8, PARAMS_LOGQ);
            frodo_unpack((uint16_t *)B_acc1, 8 * PARAMS_NBAR,
                         pk_b + (size_t)(i_block + 8) * row_bytes,
                         row_bytes * 8, PARAMS_LOGQ);

            if (i_block + 16 < PARAMS_N) {
                frodo_a_async_begin(&a_gen, next_pair, (uint32_t)(i_block + 16), 16U,
                                    (uint32_t)(PARAMS_N * sizeof(uint16_t)));
            }

            for (j_block = 0; j_block < PARAMS_N; j_block += 8) {
                frodo_load_sk_s_tile(sk_S, j_block, sk_S_fast);

                /* Strip 0: 装载 A，启动 8x8 乘，窗口内并发推进 SHAKE128 */
                OP_mat8x8_load(OP_MAT_A, cur0 + j_block, (size_t)PARAMS_N);
                OP_mat8x8_start();
                frodo_a_async_step(&a_gen);
                if (OP_mat8x8_wait() != OP_SUCCESS) {
                    clear_bytes((uint8_t *)a_buf, a_buf_bytes);
                    free(a_buf);
                    return 0;
                }
                OP_mat8x8_read_c_acc((uint16_t *)B_acc0, 8U);

                /* Strip 1: 复用 B 中的 S_tile，仅更新 A 并并发推进 SHAKE128 */
                OP_mat8x8_load(OP_MAT_A, cur1 + j_block, (size_t)PARAMS_N);
                OP_mat8x8_start();
                frodo_a_async_step(&a_gen);
                if (OP_mat8x8_wait() != OP_SUCCESS) {
                    clear_bytes((uint8_t *)a_buf, a_buf_bytes);
                    free(a_buf);
                    return 0;
                }
                OP_mat8x8_read_c_acc((uint16_t *)B_acc1, 8U);
            }

            if (i_block + 16 < PARAMS_N) {
                if (!frodo_a_async_finish(&a_gen)) {
                    clear_bytes((uint8_t *)a_buf, a_buf_bytes);
                    free(a_buf);
                    return 0;
                }
                uint16_t *tmp = cur_pair;
                cur_pair = next_pair;
                next_pair = tmp;
            }

            frodo_pack(pk_b + (size_t)i_block * row_bytes,
                       row_bytes * 8,
                       (const uint16_t *)B_acc0, 8 * PARAMS_NBAR, PARAMS_LOGQ);
            frodo_pack(pk_b + (size_t)(i_block + 8) * row_bytes,
                       row_bytes * 8,
                       (const uint16_t *)B_acc1, 8 * PARAMS_NBAR, PARAMS_LOGQ);
        }

        clear_bytes((uint8_t *)a_buf, a_buf_bytes);
        free(a_buf);
        return 1;
    }

    {
        uint16_t *cur_rows = a_buf;
        uint16_t *next_rows = double_buf ? (a_buf + strip_elems) : NULL;
        frodo_a_async_t a_gen;
        frodo_a_async_init_seed(&a_gen, seed_A);
        if (double_buf && !frodo_gen_a_strip_sync(cur_rows, 0, seed_A)) {
            clear_bytes((uint8_t *)a_buf, a_buf_bytes);
            free(a_buf);
            return 0;
        }

        for (i_block = 0; i_block < PARAMS_N; i_block += 8) {
            uint16_t B_acc[8][8];

            frodo_unpack((uint16_t *)B_acc, 8 * PARAMS_NBAR,
                         pk_b + (size_t)i_block * row_bytes,
                         row_bytes * 8, PARAMS_LOGQ);

            if (!double_buf) {
                if (!frodo_gen_a_strip_sync(cur_rows, i_block, seed_A)) {
                    clear_bytes((uint8_t *)a_buf, a_buf_bytes);
                    free(a_buf);
                    return 0;
                }
            } else if (i_block + 8 < PARAMS_N) {
                frodo_a_async_begin(&a_gen, next_rows, (uint32_t)(i_block + 8), 8U,
                                    (uint32_t)(PARAMS_N * sizeof(uint16_t)));
            }

            for (j_block = 0; j_block < PARAMS_N; j_block += 8) {
                OP_mat8x8_load(OP_MAT_A, cur_rows + j_block, (size_t)PARAMS_N);
                frodo_load_sk_s_tile(sk_S, j_block, sk_S_fast);
                OP_mat8x8_start();
                if (double_buf) {
                    frodo_a_async_step(&a_gen);
                }
                if (OP_mat8x8_wait() != OP_SUCCESS) {
                    clear_bytes((uint8_t *)a_buf, a_buf_bytes);
                    free(a_buf);
                    return 0;
                }
                OP_mat8x8_read_c_acc((uint16_t *)B_acc, 8U);
            }

            if (double_buf && i_block + 8 < PARAMS_N) {
                if (!frodo_a_async_finish(&a_gen)) {
                    clear_bytes((uint8_t *)a_buf, a_buf_bytes);
                    free(a_buf);
                    return 0;
                }
                uint16_t *tmp = cur_rows;
                cur_rows = next_rows;
                next_rows = tmp;
            }

            frodo_pack(pk_b + (size_t)i_block * row_bytes,
                       row_bytes * 8,
                       (const uint16_t *)B_acc, 8 * PARAMS_NBAR, PARAMS_LOGQ);
        }
    }

    clear_bytes((uint8_t *)a_buf, a_buf_bytes);
    free(a_buf);
    return 1;
}

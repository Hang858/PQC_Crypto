/* TEST ONLY: independent Montgomery-based OP_ntt_* v2 reference (q=7681, N=256, 8 layers). */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "operator_interface.h"
#include "ntt_roots32.h"

#define REF_Q     7681
#define REF_INV_Q (-1954291199)
#define REF_INV_N 1912
#define REF_SLOTS 16U

static int16_t g_slots[REF_SLOTS][256];
static uint8_t g_ready = 0U;

static int32_t mont_reduce(int64_t a)
{
    int64_t m = (a * (int64_t)REF_INV_Q) & 0xFFFFFFFFLL;
    int64_t r = (a - m * (int64_t)REF_Q) >> 32;
    r += (r >> 31) & REF_Q;
    return (int32_t)r;
}

int real_OP_ntt_init(const op_ntt_cfg_t *cfg)
{
    g_ready = 0U;
    if (cfg == NULL || cfg->degree != 256U || cfg->mod_q != (uint32_t)REF_Q ||
        cfg->layers != 8U || cfg->elem_bits != 16U) {
        return OP_FAILURE;
    }
    g_ready = 1U;
    return OP_SUCCESS;
}

int real_OP_ntt_load(uint32_t slot, const void *src)
{
    if (!g_ready || src == NULL || slot >= REF_SLOTS) {
        return OP_FAILURE;
    }
    memcpy(g_slots[slot], src, sizeof(g_slots[slot]));
    return OP_SUCCESS;
}

int real_OP_ntt_store(void *dst, uint32_t slot)
{
    if (!g_ready || dst == NULL || slot >= REF_SLOTS) {
        return OP_FAILURE;
    }
    memcpy(dst, g_slots[slot], sizeof(g_slots[slot]));
    return OP_SUCCESS;
}

int real_OP_ntt_op(op_ntt_op_t op, uint32_t slot_a, uint32_t slot_b, uint32_t slot_res, int async)
{
    int32_t a[256], b[256];
    (void)async;
    if (!g_ready || slot_a >= REF_SLOTS || slot_res >= REF_SLOTS) {
        return OP_FAILURE;
    }
    if ((op == OP_NTT_PWM8 || op == OP_NTT_ADD || op == OP_NTT_SUB) && slot_b >= REF_SLOTS) {
        return OP_FAILURE;
    }

    for (int i = 0; i < 256; ++i) {
        int32_t v = g_slots[slot_a][i] % REF_Q;
        if (v < 0) v += REF_Q;
        a[i] = v;
    }

    if (op == OP_NTT_FWD) {
        int t = 256;
        for (int m = 1; m < 256; m <<= 1) {
            t >>= 1;
            for (int i = 0; i < m; ++i) {
                int s = (i * t) << 1;
                int32_t w = bit_ntt_roots32[m + i];
                for (int j = s; j < s + t; ++j) {
                    int32_t u = a[j];
                    int32_t v = mont_reduce((int64_t)a[j + t] * (int64_t)w);
                    int32_t sum = u + v - REF_Q;
                    a[j] = sum + ((sum >> 31) & REF_Q);
                    int32_t diff = u - v;
                    a[j + t] = diff + ((diff >> 31) & REF_Q);
                }
            }
        }
    } else if (op == OP_NTT_INV) {
        int t = 1;
        for (int m = 256; m > 1; m >>= 1) {
            int s = 0;
            int h = m >> 1;
            for (int i = 0; i < h; ++i) {
                int32_t w = bit_ntt_roots32[256 + h + i];
                for (int j = s; j < s + t; ++j) {
                    int32_t u = a[j];
                    int32_t v = a[j + t];
                    int32_t sum = u + v - REF_Q;
                    a[j] = sum + ((sum >> 31) & REF_Q);
                    a[j + t] = mont_reduce((int64_t)(u - v) * (int64_t)w);
                }
                s += 2 * t;
            }
            t <<= 1;
        }
        for (int i = 0; i < 256; ++i) {
            a[i] = mont_reduce((int64_t)a[i] * (int64_t)REF_INV_N);
        }
    } else if (op == OP_NTT_PWM8) {
        for (int i = 0; i < 256; ++i) {
            int32_t bv = g_slots[slot_b][i] % REF_Q;
            if (bv < 0) bv += REF_Q;
            b[i] = bv;
            a[i] = mont_reduce((int64_t)a[i] * (int64_t)b[i]);
        }
    } else if (op == OP_NTT_ADD) {
        for (int i = 0; i < 256; ++i) {
            int32_t bv = g_slots[slot_b][i] % REF_Q;
            if (bv < 0) bv += REF_Q;
            int32_t sum = a[i] + bv - REF_Q;
            a[i] = sum + ((sum >> 31) & REF_Q);
        }
    } else if (op == OP_NTT_SUB) {
        for (int i = 0; i < 256; ++i) {
            int32_t bv = g_slots[slot_b][i] % REF_Q;
            if (bv < 0) bv += REF_Q;
            int32_t diff = a[i] - bv;
            a[i] = diff + ((diff >> 31) & REF_Q);
        }
    } else {
        return OP_FAILURE;
    }

    for (int i = 0; i < 256; ++i) {
        g_slots[slot_res][i] = (int16_t)a[i];
    }
    return OP_SUCCESS;
}

int real_OP_ntt_wait(void)
{
    return OP_SUCCESS;
}

void real_OP_ntt_clear(uint32_t num_slots)
{
    uint32_t n = (num_slots == 0U || num_slots > REF_SLOTS) ? REF_SLOTS : num_slots;
    memset(g_slots, 0, n * sizeof(g_slots[0]));
}

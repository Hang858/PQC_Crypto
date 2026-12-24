/* ==========================================================================
 * 统一槽位式 NTT 算子（OP_ntt_* v2）软件参考实现（算法无关）
 *
 * 与 TS300V 硬件 NTT IP 语义逐比特一致：
 *   - 8 KB 片上槽位仿真（16 位 16 槽 × 512 B；32 位 8 槽 × 1024 B）；
 *   - 支持 q=3329 (7 层 16 位无缩放 PWM7/INTT)、q=8380417 (8 层 32 位 R32^-1 PWM8 / R32 INTT)、
 *     q=7681 (8 层 16 位 R32^-1 PWM8 / 无缩放 INTT)，旋转因子于 OP_ntt_init() 按位反转实时生成。
 * ========================================================================== */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "operator_interface.h"

#ifndef NTT_HARDWARE_IMPL

#define SOFT_NTT_RAM_BYTES  8192U
#define SOFT_NTT_MAX_DEGREE 256U

static uint8_t  g_ram[SOFT_NTT_RAM_BYTES];
static uint32_t g_tw[SOFT_NTT_MAX_DEGREE];
static uint32_t g_mod_q      = 0U;
static uint32_t g_inv_scale  = 1U;
static uint32_t g_r32_inv    = 1U;
static uint32_t g_slot_bytes = 0U;
static uint32_t g_max_slots  = 0U;
static uint16_t g_degree     = 0U;
static uint8_t  g_layers     = 0U;
static uint8_t  g_elem_bits  = 0U;
static uint8_t  g_ready      = 0U;

static uint32_t mod_mul(uint32_t a, uint32_t b, uint32_t q)
{
    return (uint32_t)(((uint64_t)a * (uint64_t)b) % q);
}

static uint32_t mod_pow(uint32_t base, uint32_t exp, uint32_t q)
{
    uint32_t res = 1U;
    base %= q;
    while (exp != 0U) {
        if (exp & 1U) {
            res = mod_mul(res, base, q);
        }
        base = mod_mul(base, base, q);
        exp >>= 1;
    }
    return res;
}

static uint32_t bit_reverse(uint32_t x, uint8_t bits)
{
    uint32_t r = 0U;
    for (uint8_t i = 0U; i < bits; ++i) {
        r = (r << 1) | (x & 1U);
        x >>= 1;
    }
    return r;
}

static uint32_t load_coeff(const uint8_t *slot_ptr, uint32_t idx)
{
    int64_t v;
    if (g_elem_bits == 16U) {
        int16_t s;
        memcpy(&s, slot_ptr + idx * 2U, sizeof(s));
        v = (int64_t)s;
    } else {
        int32_t s;
        memcpy(&s, slot_ptr + idx * 4U, sizeof(s));
        v = (int64_t)s;
    }
    v %= (int64_t)g_mod_q;
    if (v < 0) {
        v += (int64_t)g_mod_q;
    }
    return (uint32_t)v;
}

static void store_coeff(uint8_t *slot_ptr, uint32_t idx, uint32_t val)
{
    if (g_elem_bits == 16U) {
        int16_t s = (int16_t)val;
        memcpy(slot_ptr + idx * 2U, &s, sizeof(s));
    } else {
        int32_t s = (int32_t)val;
        memcpy(slot_ptr + idx * 4U, &s, sizeof(s));
    }
}

int OP_ntt_init(const op_ntt_cfg_t *cfg)
{
    uint32_t zeta, n_comp, r32, inv_n;

    g_ready = 0U;
    if (cfg == NULL || cfg->degree != 256U ||
        (cfg->elem_bits != 16U && cfg->elem_bits != 32U)) {
        return OP_FAILURE;
    }

    if (cfg->mod_q == 3329U && cfg->layers == 7U && cfg->elem_bits == 16U) {
        zeta = 17U;
    } else if (cfg->mod_q == 8380417U && cfg->layers == 8U && cfg->elem_bits == 32U) {
        zeta = 1753U;
    } else if (cfg->mod_q == 7681U && cfg->layers == 8U && cfg->elem_bits == 16U) {
        zeta = 7146U;
    } else {
        return OP_FAILURE;
    }

    g_mod_q      = cfg->mod_q;
    g_degree     = cfg->degree;
    g_layers     = cfg->layers;
    g_elem_bits  = cfg->elem_bits;
    g_slot_bytes = (uint32_t)cfg->degree * (uint32_t)(cfg->elem_bits >> 3);
    g_max_slots  = SOFT_NTT_RAM_BYTES / g_slot_bytes;

    n_comp = 1U << cfg->layers;
    for (uint32_t k = 0U; k < n_comp; ++k) {
        g_tw[k] = mod_pow(zeta, bit_reverse(k, cfg->layers), g_mod_q);
    }

    r32 = (uint32_t)((UINT64_C(1) << 32) % g_mod_q);
    g_r32_inv = mod_pow(r32, g_mod_q - 2U, g_mod_q);
    inv_n = mod_pow(n_comp, g_mod_q - 2U, g_mod_q);
    /* 32-bit 模式 INTT 带 R32 补偿以抵消 PWM8 的 R32^-1 缩放；16-bit 模式 INTT 无缩放 */
    g_inv_scale = (cfg->elem_bits == 32U) ? mod_mul(inv_n, r32, g_mod_q) : inv_n;

    g_ready = 1U;
    return OP_SUCCESS;
}

int OP_ntt_load(uint32_t slot, const void *src)
{
    if (!g_ready || src == NULL || slot >= g_max_slots) {
        return OP_FAILURE;
    }
    memcpy(g_ram + slot * g_slot_bytes, src, g_slot_bytes);
    return OP_SUCCESS;
}

int OP_ntt_store(void *dst, uint32_t slot)
{
    if (!g_ready || dst == NULL || slot >= g_max_slots) {
        return OP_FAILURE;
    }
    memcpy(dst, g_ram + slot * g_slot_bytes, g_slot_bytes);
    return OP_SUCCESS;
}

int OP_ntt_op(op_ntt_op_t op, uint32_t slot_a, uint32_t slot_b, uint32_t slot_res, int async)
{
    uint32_t a[SOFT_NTT_MAX_DEGREE];
    uint32_t b[SOFT_NTT_MAX_DEGREE];
    uint32_t out[SOFT_NTT_MAX_DEGREE];
    const uint32_t q = g_mod_q;
    const uint32_t n = g_degree;
    const uint32_t n_comp = 1U << g_layers;

    (void)async;
    if (!g_ready || slot_a >= g_max_slots || slot_res >= g_max_slots) {
        return OP_FAILURE;
    }
    if ((op == OP_NTT_PWM7 || op == OP_NTT_PWM8 ||
         op == OP_NTT_ADD || op == OP_NTT_SUB) && slot_b >= g_max_slots) {
        return OP_FAILURE;
    }

    for (uint32_t i = 0U; i < n; ++i) {
        a[i] = load_coeff(g_ram + slot_a * g_slot_bytes, i);
    }

    switch (op) {
        case OP_NTT_FWD: {
            uint32_t t = n;
            for (uint32_t m = 1U; m < n_comp; m <<= 1) {
                t >>= 1;
                for (uint32_t i = 0U; i < m; ++i) {
                    uint32_t w = g_tw[m + i];
                    uint32_t s = (i * t) << 1;
                    for (uint32_t j = s; j < s + t; ++j) {
                        uint32_t u = a[j];
                        uint32_t v = mod_mul(a[j + t], w, q);
                        uint32_t sum = u + v;
                        if (sum >= q) sum -= q;
                        uint32_t diff = (u >= v) ? (u - v) : (u + q - v);
                        a[j] = sum;
                        a[j + t] = diff;
                    }
                }
            }
            for (uint32_t i = 0U; i < n; ++i) {
                out[i] = a[i];
            }
            break;
        }
        case OP_NTT_INV: {
            uint32_t t = n / n_comp;
            for (uint32_t m = n_comp; m > 1U; m >>= 1) {
                uint32_t h = m >> 1;
                uint32_t s = 0U;
                for (uint32_t i = 0U; i < h; ++i) {
                    uint32_t w = q - g_tw[2U * h - 1U - i];
                    for (uint32_t j = s; j < s + t; ++j) {
                        uint32_t u = a[j];
                        uint32_t v = a[j + t];
                        uint32_t sum = u + v;
                        if (sum >= q) sum -= q;
                        uint32_t diff = (u >= v) ? (u - v) : (u + q - v);
                        a[j] = sum;
                        a[j + t] = mod_mul(diff, w, q);
                    }
                    s += 2U * t;
                }
                t <<= 1;
            }
            for (uint32_t i = 0U; i < n; ++i) {
                out[i] = mod_mul(a[i], g_inv_scale, q);
            }
            break;
        }
        case OP_NTT_PWM7: {
            if (g_layers != 7U) {
                return OP_FAILURE;
            }
            for (uint32_t i = 0U; i < n; ++i) {
                b[i] = load_coeff(g_ram + slot_b * g_slot_bytes, i);
            }
            for (uint32_t i = 0U, k = 0U; i < n; i += 4U, ++k) {
                uint32_t z = g_tw[64U + k];
                uint32_t zn = q - z;
                uint32_t t0 = mod_mul(a[i + 0U], b[i + 0U], q);
                uint32_t t1 = mod_mul(mod_mul(a[i + 1U], b[i + 1U], q), z, q);
                out[i + 0U] = (t0 + t1 >= q) ? (t0 + t1 - q) : (t0 + t1);
                t0 = mod_mul(a[i + 0U], b[i + 1U], q);
                t1 = mod_mul(a[i + 1U], b[i + 0U], q);
                out[i + 1U] = (t0 + t1 >= q) ? (t0 + t1 - q) : (t0 + t1);

                t0 = mod_mul(a[i + 2U], b[i + 2U], q);
                t1 = mod_mul(mod_mul(a[i + 3U], b[i + 3U], q), zn, q);
                out[i + 2U] = (t0 + t1 >= q) ? (t0 + t1 - q) : (t0 + t1);
                t0 = mod_mul(a[i + 2U], b[i + 3U], q);
                t1 = mod_mul(a[i + 3U], b[i + 2U], q);
                out[i + 3U] = (t0 + t1 >= q) ? (t0 + t1 - q) : (t0 + t1);
            }
            break;
        }
        case OP_NTT_PWM8: {
            if (g_layers != 8U) {
                return OP_FAILURE;
            }
            for (uint32_t i = 0U; i < n; ++i) {
                b[i] = load_coeff(g_ram + slot_b * g_slot_bytes, i);
                out[i] = mod_mul(mod_mul(a[i], b[i], q), g_r32_inv, q);
            }
            break;
        }
        case OP_NTT_ADD: {
            for (uint32_t i = 0U; i < n; ++i) {
                uint32_t bv = load_coeff(g_ram + slot_b * g_slot_bytes, i);
                uint32_t sum = a[i] + bv;
                out[i] = (sum >= q) ? (sum - q) : sum;
            }
            break;
        }
        case OP_NTT_SUB: {
            for (uint32_t i = 0U; i < n; ++i) {
                uint32_t bv = load_coeff(g_ram + slot_b * g_slot_bytes, i);
                out[i] = (a[i] >= bv) ? (a[i] - bv) : (a[i] + q - bv);
            }
            break;
        }
        default:
            return OP_FAILURE;
    }

    for (uint32_t i = 0U; i < n; ++i) {
        store_coeff(g_ram + slot_res * g_slot_bytes, i, out[i]);
    }
    return OP_SUCCESS;
}

int OP_ntt_wait(void)
{
    return OP_SUCCESS;
}

void OP_ntt_clear(uint32_t num_slots)
{
    size_t nbytes = (num_slots == 0U || !g_ready || num_slots >= g_max_slots)
                  ? sizeof(g_ram)
                  : (size_t)num_slots * g_slot_bytes;
    volatile uint8_t *p = g_ram;
    for (size_t i = 0U; i < nbytes; ++i) {
        p[i] = 0U;
    }
}

#else
typedef int op_ntt_hw_unused_t;
#endif

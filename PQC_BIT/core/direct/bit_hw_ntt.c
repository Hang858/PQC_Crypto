#ifdef BIT_DIRECT_HW_NTT
#include "bit_hw_ntt.h"
#include "operator_interface.h"
#include "ct.h"
#include "poly.h"

#include <stdlib.h>
#include <string.h>

_Static_assert(BIT_N == 256 && BIT_Q == 7681 && BIT_L == 3 && BIT_K == 3, "TS300V NTT profile");

/* TS300V 16-bit 8-layer NTT twiddle table for q = 7681 (loaded once in bit_hw_ntt_init). */
static const uint32_t BIT_NTT_OMEGA[192] = {
    364975553U, 255856448U, 265818072U, 208538734U, 359601519U, 342430825U,  72090700U, 242224752U,
     92669318U, 391911260U, 188484412U, 351409394U, 339874882U,  54657858U, 355931447U,   7929977U,
    462953368U, 125896577U, 185469710U, 220466468U, 418453745U,  97191371U,  99943925U, 335811588U,
    242880122U, 131467222U, 398596034U, 372774456U, 356783428U, 373233215U, 184552192U, 136841256U,
    319623949U,   6750311U, 133892091U, 409606250U, 416815320U,  91686263U, 469703679U, 309662325U,
    467409884U, 100599295U, 206638161U, 351999227U, 337253402U, 247205564U, 343479417U, 167447035U,
    477437045U, 295375259U, 380114600U, 270405662U,  28705206U, 458890074U, 388044577U, 417863912U,
     53084970U, 379721378U,    458759U,  41812606U, 261623704U, 113903306U, 235933200U, 289345855U,
    174656105U, 385488634U, 452074226U,  69207072U, 363599276U, 275320937U, 216927470U, 426842481U,
    169019923U, 447093414U, 173607513U, 361829777U, 125765503U, 100402684U, 471538715U, 476912749U,
     47645399U,  99681777U, 100468221U,  95946168U, 412555415U, 278728861U, 323621706U, 443030120U,
    245763750U, 322376503U, 412293267U, 398661571U, 185797395U, 322245429U, 253300505U, 146344121U,
    334828533U,  98108889U, 206113865U,  88474950U, 110167697U, 188943171U, 145754288U, 268242941U,
     24445301U, 142542975U, 241962604U,  47842010U, 346690730U, 460135277U, 388306725U, 297931202U,
    223939929U, 490675519U, 182782693U, 191302503U, 324342613U, 364910016U, 156305745U, 223153485U,
    434313699U, 392107871U, 426973555U, 226495872U,    131074U, 443423342U, 252317450U, 344396935U,
     38799317U, 184290995U,  33364102U, 284298105U, 240979801U, 263722085U, 458037116U, 287970698U,
     99556677U, 347019908U, 355141654U,  50927464U, 139598349U, 411372346U, 165943392U, 284826053U,
    415697193U, 338564354U, 280035411U, 449255435U,  42075949U, 451546005U, 136515857U,  19209359U,
     38605177U, 309198972U, 147984069U, 451219878U, 218501491U, 282791776U, 475274351U, 243992459U,
    153357131U, 225054755U, 196481295U, 178195845U, 418515711U, 226102970U, 147261981U,  70261129U,
     29559522U,  14550704U, 386797606U,  75432370U, 191240220U, 153294978U, 261361681U, 234690511U,
    367658081U, 487922765U,  96738159U, 459473611U, 254738583U,  77404494U, 488575019U, 181340490U,
    258022896U, 344659504U,  88344758U, 419633760U, 135793769U, 141624945U, 368450003U, 491657511U
};

void BIT_NAMESPACE(ntt_forward)(int16_t a[BIT_N]);
void BIT_NAMESPACE(ntt_inverse)(int16_t a[BIT_N]);

static uint8_t hardware_error;  /* 锁存异常标志：任意 OP_ntt_* 失败后置 1，仅 init 复位 */
static uint16_t product_scale;  /* 上电自检标定的 PWM8 补偿系数（TS300V 为 5569 = 2^32 mod 7681） */
static int16_t ntt_stage_buf[BIT_N] __attribute__((aligned(4))); /* 复用的 512 B 驻留缓冲 */

int bit_hw_ntt_failed(void)
{
    return hardware_error ? 1 : 0;
}

void bit_hw_ntt_forward(int16_t a[BIT_N])
{
    if (hardware_error ||
        OP_ntt_load(13U, a) != OP_SUCCESS ||
        OP_ntt_op(OP_NTT_FWD, 13U, 0U, 15U, 0) != OP_SUCCESS ||
        OP_ntt_store(a, 15U) != OP_SUCCESS) {
        hardware_error = 1U;
        bit_zeroize(a, BIT_N * sizeof(*a));
    }
}

void bit_hw_ntt_inverse(int16_t a[BIT_N])
{
    if (hardware_error ||
        OP_ntt_load(13U, a) != OP_SUCCESS ||
        OP_ntt_op(OP_NTT_INV, 13U, 0U, 15U, 0) != OP_SUCCESS ||
        OP_ntt_store(a, 15U) != OP_SUCCESS) {
        hardware_error = 1U;
        bit_zeroize(a, BIT_N * sizeof(*a));
    }
}

void bit_hw_ntt_product(int16_t out[BIT_N], const int16_t a[BIT_N], const int16_t b[BIT_N])
{
    if (hardware_error ||
        OP_ntt_load(13U, a) != OP_SUCCESS ||
        OP_ntt_load(14U, b) != OP_SUCCESS ||
        OP_ntt_op(OP_NTT_PWM8, 13U, 14U, 15U, 0) != OP_SUCCESS ||
        OP_ntt_store(out, 15U) != OP_SUCCESS) {
        hardware_error = 1U;
        bit_zeroize(out, BIT_N * sizeof(*out));
    }
}

void bit_hw_ntt_reduce_product_row(int16_t out[BIT_N], const int32_t acc[BIT_N])
{
    for (unsigned i = 0; i < BIT_N; ++i)
        out[i] = (int16_t)reduce_barrett((int32_t)reduce_barrett(acc[i]) * product_scale);
}

/* ==========================================================================
 * 16 槽驻留流水线编排（异步启动与搬运前自动串行化由 OP_ntt_* 底层统一保证）
 * ========================================================================== */

void bit_hw_ntt_load_b(const int16_t b[BIT_K][BIT_N])
{
    if (hardware_error)
        return;
    for (unsigned i = 0; i < BIT_K; ++i) {
        if (OP_ntt_load(6U + i, b[i]) != OP_SUCCESS ||
            OP_ntt_op(OP_NTT_FWD, 6U + i, 0U, 6U + i, 1) != OP_SUCCESS) {
            hardware_error = 1U;
            return;
        }
    }
}

void bit_hw_ntt_load_s0(const int16_t s0[BIT_L][BIT_N])
{
    if (hardware_error)
        return;
    int16_t *tmp = ntt_stage_buf;
    const int32_t ps = (int32_t)product_scale;
    for (unsigned i = 0; i < BIT_L; ++i) {
        for (unsigned j = 0; j < BIT_N; ++j) {
            const int32_t u = (int32_t)s0[i][j] * ps;
            tmp[j] = (int16_t)(u + (BIT_Q & (u >> 31)));
        }
        if (OP_ntt_load(9U + i, tmp) != OP_SUCCESS ||
            OP_ntt_op(OP_NTT_FWD, 9U + i, 0U, 9U + i, 1) != OP_SUCCESS) {
            hardware_error = 1U;
            break;
        }
    }
    bit_zeroize(tmp, BIT_N * sizeof(*tmp));
}

void bit_hw_ntt_load_y(const int16_t y[BIT_L + BIT_K + 1][BIT_N])
{
    if (hardware_error)
        return;
    int16_t *tmp = ntt_stage_buf;
    const int32_t ps = (int32_t)product_scale;
    for (unsigned k = 0; k < BIT_L + 1U; ++k) {
        const int16_t *src = (k < BIT_L) ? y[k + 1U] : y[0];
        for (unsigned j = 0; j < BIT_N; ++j)
            tmp[j] = (int16_t)reduce_barrett((int32_t)src[j] * ps);
        if (OP_ntt_load(9U + k, tmp) != OP_SUCCESS ||
            OP_ntt_op(OP_NTT_FWD, 9U + k, 0U, 9U + k, 1) != OP_SUCCESS) {
            hardware_error = 1U;
            break;
        }
    }
    bit_zeroize(tmp, BIT_N * sizeof(*tmp));
}

void bit_hw_ntt_load_z1(int16_t z1[BIT_L + 1][BIT_N])
{
    if (hardware_error)
        return;
    int16_t *tmp = ntt_stage_buf;
    const int32_t ps = (int32_t)product_scale;
    for (unsigned k = 0; k < BIT_L + 1U; ++k) {
        const int16_t *vec = (k < BIT_L) ? z1[k + 1U] : z1[0];
        for (unsigned j = 0; j < BIT_N; ++j)
            tmp[j] = (int16_t)reduce_barrett((int32_t)vec[j] * ps);
        if (OP_ntt_load(9U + k, tmp) != OP_SUCCESS ||
            OP_ntt_op(OP_NTT_FWD, 9U + k, 0U, 9U + k, 1) != OP_SUCCESS) {
            hardware_error = 1U;
            break;
        }
    }
}

void bit_hw_ntt_row_acc_slot(int is_first, const int16_t a[BIT_N], unsigned v_slot)
{
    if (hardware_error || OP_ntt_load(13U, a) != OP_SUCCESS) {
        hardware_error = 1U;
        return;
    }
    if (is_first) {
        if (OP_ntt_op(OP_NTT_PWM8, 13U, v_slot, 15U, 1) != OP_SUCCESS)
            hardware_error = 1U;
    } else {
        if (OP_ntt_op(OP_NTT_PWM8, 13U, v_slot, 14U, 0) != OP_SUCCESS ||
            OP_ntt_op(OP_NTT_ADD, 15U, 14U, 15U, 1) != OP_SUCCESS)
            hardware_error = 1U;
    }
}

void bit_hw_ntt_row_finish_start(int b_slot)
{
    if (hardware_error)
        return;
    if (b_slot >= 0) {
        if (OP_ntt_op(OP_NTT_PWM8, (uint32_t)b_slot, 12U, 14U, 0) != OP_SUCCESS ||
            OP_ntt_op(OP_NTT_SUB, 15U, 14U, 15U, 0) != OP_SUCCESS) {
            hardware_error = 1U;
            return;
        }
    }
    if (OP_ntt_op(OP_NTT_INV, 15U, 0U, 15U, 1) != OP_SUCCESS)
        hardware_error = 1U;
}

void bit_hw_ntt_row_finish_read(int16_t out[BIT_N])
{
    if (hardware_error || OP_ntt_store(out, 15U) != OP_SUCCESS) {
        hardware_error = 1U;
        bit_zeroize(out, BIT_N * sizeof(*out));
    }
}

void bit_hw_ntt_row_scale_signed(int16_t out[BIT_N])
{
    for (unsigned j = 0; j < BIT_N; ++j) {
        const int32_t v = out[j];
        out[j] = (int16_t)(v - (BIT_Q & ((BIT_Q_HALF - v) >> 31)));
    }
}

void bit_hw_ntt_prepare_se(const int16_t s0[BIT_L][BIT_N], const int16_t e[BIT_K][BIT_N])
{
    if (hardware_error)
        return;
    int16_t *tmp = ntt_stage_buf;
    const int32_t ps = (int32_t)product_scale;
    for (unsigned i = 0; i < BIT_L + BIT_K && !hardware_error; ++i) {
        const int16_t *src = (i < BIT_L) ? s0[i] : e[i - BIT_L];
        for (unsigned j = 0; j < BIT_N; ++j) {
            const int32_t u = (int32_t)src[j] * ps;
            tmp[j] = (int16_t)(u + (BIT_Q & (u >> 31)));
        }
        if (OP_ntt_load(i, tmp) != OP_SUCCESS ||
            OP_ntt_op(OP_NTT_FWD, i, 0U, i, 1) != OP_SUCCESS) {
            hardware_error = 1U;
            break;
        }
    }
    bit_zeroize(tmp, BIT_N * sizeof(*tmp));
}

void bit_hw_ntt_mul_se(int16_t c_s[BIT_L][BIT_N], int16_t c_e[BIT_K][BIT_N],
                       const int16_t c_poly[BIT_N])
{
    if (hardware_error)
        return;
    int16_t *tmp = ntt_stage_buf;
    for (unsigned j = 0; j < BIT_N; ++j)
        tmp[j] = (int16_t)(c_poly[j] + ((c_poly[j] >> 15) & BIT_Q));
    if (OP_ntt_load(13U, tmp) != OP_SUCCESS ||
        OP_ntt_op(OP_NTT_FWD, 13U, 0U, 13U, 0) != OP_SUCCESS) {
        bit_zeroize(tmp, BIT_N * sizeof(*tmp));
        hardware_error = 1U;
        return;
    }
    bit_zeroize(tmp, BIT_N * sizeof(*tmp));

    for (unsigned i = 0; i < BIT_L + BIT_K; ++i) {
        if (OP_ntt_op(OP_NTT_PWM8, i, 13U, 14U, 0) != OP_SUCCESS ||
            OP_ntt_op(OP_NTT_INV, 14U, 0U, 14U, 1) != OP_SUCCESS) {
            hardware_error = 1U;
            return;
        }
        if (i > 0U) {
            int16_t *prev = (i <= BIT_L) ? c_s[i - 1U] : c_e[i - 1U - BIT_L];
            for (unsigned j = 0; j < BIT_N; ++j) {
                const int32_t v = prev[j];
                prev[j] = (int16_t)(v - (BIT_Q & ((BIT_Q_HALF - v) >> 31)));
            }
        }
        int16_t *dst = (i < BIT_L) ? c_s[i] : c_e[i - BIT_L];
        if (OP_ntt_store(dst, 14U) != OP_SUCCESS) {
            hardware_error = 1U;
            return;
        }
    }
    int16_t *last = c_e[BIT_K - 1U];
    for (unsigned j = 0; j < BIT_N; ++j) {
        const int32_t v = last[j];
        last[j] = (int16_t)(v - (BIT_Q & ((BIT_Q_HALF - v) >> 31)));
    }
}

void bit_hw_ntt_clear_se(void)
{
    OP_ntt_clear(0U);
    bit_zeroize(ntt_stage_buf, sizeof(ntt_stage_buf));
}

int bit_hw_ntt_init(void)
{
    static const op_ntt_cfg_t cfg = {
        BIT_NTT_OMEGA,
        (uint32_t)(sizeof(BIT_NTT_OMEGA) / sizeof(BIT_NTT_OMEGA[0])),
        BIT_Q,
        BIT_N,
        8U,
        16U,
        8U
    };
    struct {
        int16_t a[BIT_N];
        int16_t expected[BIT_N];
        int16_t b[BIT_N];
    } *ws;
    int rc = -1;

    ws = malloc(sizeof(*ws));
    if (ws == NULL)
        return -1;

    hardware_error = 0U;
    product_scale = 0U;
    if (OP_ntt_init(&cfg) != OP_SUCCESS) {
        rc = -1;
        goto cleanup;
    }

    for (unsigned i = 0; i < BIT_N; ++i)
        ws->expected[i] = ws->a[i] = (int16_t)((17 + 97 * i + 23 * i * i) % BIT_Q);
    BIT_NAMESPACE(ntt_forward)(ws->expected);
    bit_hw_ntt_forward(ws->a);
    if (bit_hw_ntt_failed() || memcmp(ws->a, ws->expected, sizeof(ws->a)) != 0) {
        rc = -2;
        goto cleanup;
    }
    BIT_NAMESPACE(ntt_inverse)(ws->expected);
    bit_hw_ntt_inverse(ws->a);
    if (bit_hw_ntt_failed() || memcmp(ws->a, ws->expected, sizeof(ws->a)) != 0) {
        rc = -3;
        goto cleanup;
    }

    for (unsigned i = 0; i < BIT_N; ++i)
        ws->a[i] = ws->b[i] = 1;
    bit_hw_ntt_product(ws->expected, ws->a, ws->b);
    static const uint16_t scales[] = {5569, 4088, 1};
    for (unsigned i = 0; i < sizeof(scales) / sizeof(scales[0]); ++i)
        if (reduce_barrett((int32_t)scales[i] * ws->expected[0]) == 1)
            product_scale = scales[i];
    if (bit_hw_ntt_failed() || product_scale == 0U) {
        rc = -4;
        goto cleanup;
    }

    for (unsigned i = 0; i < BIT_N; ++i) {
        ws->a[i] = (int16_t)((137 * i + 7) % BIT_Q);
        ws->b[i] = (int16_t)((97 * i + 19) % BIT_Q);
    }
    bit_hw_ntt_product(ws->expected, ws->a, ws->b);
    for (unsigned i = 0; i < BIT_N; ++i)
        if (reduce_barrett((int32_t)ws->expected[i] * product_scale) !=
            reduce_barrett((int32_t)ws->a[i] * ws->b[i])) {
            rc = -5;
            goto cleanup;
        }
    rc = bit_hw_ntt_failed() ? -5 : 0;
cleanup:
    free(ws);
    return rc;
}
#else
typedef int bit_hw_ntt_unused_t;
#endif

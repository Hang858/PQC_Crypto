#include "ntt.h"
#include "operator_interface.h"
#include "ntt_ll_drv.h"
#include "ntt_reg.h"
#include "lac_ntt.h"

/* The TS300V 16-bit datapath uses ordinary residues for NTT, INTT and
 * PWM7. The generic operator API uses R32 roots and a 1/R32 product.
 * Keep lanes B[0..3] resident in slots 1..4. Slot 5 never aliases A or B. */
enum { Q = RL_KEM_Q, R = 65536 % Q, R2 = R * R % Q, RESULT = 5 * 512 };
_Static_assert(RESULT + 512 <= NTT_MAX_RAM1_SIZE, "NTT RAM layout");

int32_t OP_ntt256_init(const int32_t *omega, int32_t count, int32_t q,
                       int32_t inv_q, int32_t inv_n, int32_t k)
{
    if (!omega || count != 2 || q != Q || k != 1 ||
        (uint32_t)inv_q * Q != 1u || inv_n < 0 || inv_n >= Q || inv_n * 128 % Q != R2 * R % Q)
        return OP_FAILURE;
    /* RAM3 follows the ML-KEM seven-stage layout. Entry 0 holds R^2.
     * Duplicate each Montgomery root across the two 16-bit halfwords. */
    uint32_t roots[128];
    roots[0] = R2 * 0x10001u;
    for (unsigned i = 1; i < 128; ++i) {
        int16_t t = rl_kem_montgomery_reduce(omega[i]);
        roots[i] = (uint32_t)(t + ((t >> 15) & Q)) * 0x10001u;
    }
    return ntt_init(roots, 128, Q, NTTMR_COENUM_256 | NTTMR_LOOP_7 |
                    NTTMR_SEL_16BIT | NTTMR_PARAM_D_8);
}

int lac_load_lane(unsigned slot, const int32_t *in)
{
    _Alignas(4) int16_t buf[256];
    if (slot > 4 || !in) return OP_FAILURE;
    for (unsigned i = 0; i < 256; ++i) buf[i] = (int16_t)in[i];
    return ntt_write_poly16(slot * 512, buf);
}

static int read_lane(int32_t *out, unsigned mode)
{
    _Alignas(4) int16_t buf[256];
    if (!out || ntt_wait_done() || ntt_read_poly16(buf, RESULT)) return OP_FAILURE;
    for (unsigned i = 0; i < 256; ++i) {
        int32_t x = buf[i];
#if RL_KEM_Q == 769
        if (mode == NTTMR_MODE_INTT) x = rl_kem_mod_q(x * R);
        if (mode == NTTMR_MODE_PWM7) {
            int16_t t = rl_kem_montgomery_reduce(rl_kem_montgomery_reduce(x));
            x = t + ((t >> 15) & Q);
        }
#else
        (void)mode;
#endif
        out[i] = x;
    }
    return OP_SUCCESS;
}

static int transform(int32_t *out, const int32_t *in, unsigned mode)
{
    if (!out || lac_load_lane(0, in) || ntt_start_op(mode, 0, 0, RESULT))
        return OP_FAILURE;
    return read_lane(out, mode);
}

int32_t OP_ntt256(int32_t out[256], const int32_t in[256], int32_t index)
{
    return index == 0 ? transform(out, in, NTTMR_MODE_NTT) : OP_FAILURE;
}

int32_t OP_intt256(int32_t out[256], const int32_t in[256], int32_t index)
{
    return index == 1 ? transform(out, in, NTTMR_MODE_INTT) : OP_FAILURE;
}

int lac_start_product(unsigned slot)
{
    if (!slot || slot > 4) return OP_FAILURE;
    return ntt_start_op(NTTMR_MODE_PWM7, 0, slot * 512, RESULT);
}

int lac_finish_product(int32_t *out)
{
    return read_lane(out, NTTMR_MODE_PWM7);
}

int32_t OP_cwm(int32_t *out, const int32_t *a, const int32_t *b, int32_t n,
               int32_t q, int32_t k)
{
    if (!out || n != 256 || q != Q || k != 1 || lac_load_lane(0, a) ||
        lac_load_lane(1, b) || lac_start_product(1)) return OP_FAILURE;
    return lac_finish_product(out);
}

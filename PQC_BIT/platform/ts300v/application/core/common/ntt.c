/* OP_ntt_* v2 adapter: 16-bit slot-based NTT (N=256, q=7681, 8 layers). */
#include "ntt.h"
#include "operator_interface.h"
#include "symmetric.h"
#include <stdlib.h>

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

static void normalize_poly16(int16_t dst[BIT_N], const int16_t src[BIT_N])
{
    for (int i = 0; i < BIT_N; ++i) {
        int32_t v = reduce_barrett((int32_t)src[i]);
        dst[i] = (int16_t)(v + ((v >> 31) & BIT_Q));
    }
}

int bit_ntt_init(void)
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
    return (OP_ntt_init(&cfg) == OP_SUCCESS) ? 0 : -1;
}

static int transform(int16_t *out, const int16_t *in, bit_ntt_workspace *s, int inverse)
{
    int16_t *buf = (int16_t *)(void *)s->x;
    normalize_poly16(buf, in);
    if (OP_ntt_load(0U, buf) != OP_SUCCESS ||
        OP_ntt_op(inverse ? OP_NTT_INV : OP_NTT_FWD, 0U, 0U, 0U, 0) != OP_SUCCESS ||
        OP_ntt_store(out, 0U) != OP_SUCCESS) {
        return -1;
    }
    return 0;
}

int ntt_forward_ws(int16_t *out, const int16_t *in, bit_ntt_workspace *s)
{
    return transform(out, in, s, 0);
}

int ntt_inverse_ws(int16_t *out, const int16_t *in, bit_ntt_workspace *s)
{
    return transform(out, in, s, 1);
}

int ntt_basemul_raw_ws(int16_t *out, const int16_t *a, const int16_t *b, bit_ntt_workspace *s)
{
    int16_t *ax = (int16_t *)(void *)s->x;
    int16_t *by = (int16_t *)(void *)s->y;
    normalize_poly16(ax, a);
    normalize_poly16(by, b);
    if (OP_ntt_load(0U, ax) != OP_SUCCESS ||
        OP_ntt_load(1U, by) != OP_SUCCESS ||
        OP_ntt_op(OP_NTT_PWM8, 0U, 1U, 2U, 0) != OP_SUCCESS ||
        OP_ntt_store(out, 2U) != OP_SUCCESS) {
        return -1;
    }
    return 0;
}

int ntt_montgomery_lift_ws(int16_t *a, bit_ntt_workspace *s)
{
    (void)s;
    for (int i = 0; i < BIT_N; ++i)
        a[i] = (int16_t)reduce_barrett((int32_t)a[i] * 5569);
    return 0;
}

static int standalone(int kind, int16_t *out, const int16_t *a, const int16_t *b)
{
    bit_ntt_workspace *s = malloc(sizeof(*s));
    if (s == NULL) return -1;
    int rc = -1;
    if (bit_ntt_init() != 0) goto done;
    if (kind < 2) {
        rc = transform(out, a, s, kind);
    } else if (kind == 2) {
        rc = ntt_basemul_raw_ws(out, a, b, s);
    } else if (kind == 3) {
        int16_t *prod = (int16_t *)(void *)s->z;
        if (ntt_basemul_raw_ws(prod, a, b, s) != 0) goto done;
        for (int i = 0; i < BIT_N; ++i) {
            int32_t sum = (int32_t)out[i] + prod[i] - BIT_Q;
            out[i] = (int16_t)(sum + ((sum >> 31) & BIT_Q));
        }
        rc = 0;
    } else {
        rc = ntt_montgomery_lift_ws(out, s);
    }
done:
    bit_secure_zero(s, sizeof(*s));
    free(s);
    return rc;
}

int ntt_forward(int16_t a[BIT_N]) { return standalone(0, a, a, NULL); }
int ntt_inverse(int16_t a[BIT_N]) { return standalone(1, a, a, NULL); }
int ntt_basemul_raw(int16_t *out, const int16_t *a, const int16_t *b) { return standalone(2, out, a, b); }
int ntt_basemul_acc_raw(int16_t *out, const int16_t *a, const int16_t *b) { return standalone(3, out, a, b); }
int ntt_montgomery_lift(int16_t a[BIT_N]) { return standalone(4, a, NULL, NULL); }

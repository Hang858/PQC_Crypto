#include <stdint.h>
#include "mldsa44_params.h"
#include "poly_def.h"
#include "mldsa44_poly.h"
#include "mldsa.h"

#if ENABLE_MLDSA_44
struct PolyFunctions const mldsa44_poly_funcs = {
    .rej_eta = mldsa44_rej_eta,
    .polyeta_pack = mldsa44_polyeta_pack,
    .polyeta_unpack = mldsa44_polyeta_unpack,
    .polyz_pack = mldsa44_polyz_pack,
    .polyz_unpack = mldsa44_polyz_unpack,
    .polyw1_pack = mldsa44_polyw1_pack
};

/*************************************************
* Name:        mldsa44_rej_eta
*
* Description: Sample uniformly random coefficients in [-ETA, ETA] by
*              performing rejection sampling on array of random bytes.
*
* Arguments:   - int32_t *a: pointer to output array (allocated)
*              - uint32_t len: number of coefficients to be sampled
*              - const uint8_t *buf: array of random bytes
*              - uint32_t buflen: length of array of random bytes
*
* Returns number of sampled coefficients. Can be smaller than len if not enough
* random bytes were given.
**************************************************/
uint32_t mldsa44_rej_eta(int32_t *a,
        uint32_t len,
        const uint8_t *buf,
        uint32_t buflen) {
    uint32_t ctr, pos;
    uint32_t t0, t1;

    ctr = pos = 0;
    while (ctr < len && pos < buflen) {
        t0 = buf[pos] & 0x0F;
        t1 = buf[pos++] >> 4;

        if (t0 < 15) {
            t0 = t0 - (205 * t0 >> 10) * 5;
            a[ctr++] = 2 - t0;
        }
        if (t1 < 15 && ctr < len) {
            t1 = t1 - (205 * t1 >> 10) * 5;
            a[ctr++] = 2 - t1;
        }
    }

    return ctr;
}

/*************************************************
* Name:        mldsa44_polyeta_pack
*
* Description: Bit-pack polynomial with coefficients in [-ETA,ETA].
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYETA_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void mldsa44_polyeta_pack(uint8_t *r, const poly *a) {
    unsigned int i;
    uint8_t t[8];

    for (i = 0; i < N / 8; ++i) {
        t[0] = (uint8_t) (MLDSA44_ETA - a->coeffs[8 * i + 0]);
        t[1] = (uint8_t) (MLDSA44_ETA - a->coeffs[8 * i + 1]);
        t[2] = (uint8_t) (MLDSA44_ETA - a->coeffs[8 * i + 2]);
        t[3] = (uint8_t) (MLDSA44_ETA - a->coeffs[8 * i + 3]);
        t[4] = (uint8_t) (MLDSA44_ETA - a->coeffs[8 * i + 4]);
        t[5] = (uint8_t) (MLDSA44_ETA - a->coeffs[8 * i + 5]);
        t[6] = (uint8_t) (MLDSA44_ETA - a->coeffs[8 * i + 6]);
        t[7] = (uint8_t) (MLDSA44_ETA - a->coeffs[8 * i + 7]);

        r[3 * i + 0]  = (t[0] >> 0) | (t[1] << 3) | (t[2] << 6);
        r[3 * i + 1]  = (t[2] >> 2) | (t[3] << 1) | (t[4] << 4) | (t[5] << 7);
        r[3 * i + 2]  = (t[5] >> 1) | (t[6] << 2) | (t[7] << 5);
    }
}

/*************************************************
* Name:        mldsa44_polyeta_unpack
*
* Description: Unpack polynomial with coefficients in [-ETA,ETA].
*
* Arguments:   - poly *r: pointer to output polynomial
*              - const uint8_t *a: byte array with bit-packed polynomial
**************************************************/
void mldsa44_polyeta_unpack(poly *r, const uint8_t *a) {
    unsigned int i;

    for (i = 0; i < N / 8; ++i) {
        uint32_t b0 = a[3 * i + 0];
        uint32_t b1 = a[3 * i + 1];
        uint32_t b2 = a[3 * i + 2];

        r->coeffs[8 * i + 0] = MLDSA44_ETA - (int32_t)(b0 & 7U);
        r->coeffs[8 * i + 1] = MLDSA44_ETA - (int32_t)((b0 >> 3) & 7U);
        r->coeffs[8 * i + 2] = MLDSA44_ETA - (int32_t)(((b0 >> 6) | (b1 << 2)) & 7U);
        r->coeffs[8 * i + 3] = MLDSA44_ETA - (int32_t)((b1 >> 1) & 7U);
        r->coeffs[8 * i + 4] = MLDSA44_ETA - (int32_t)((b1 >> 4) & 7U);
        r->coeffs[8 * i + 5] = MLDSA44_ETA - (int32_t)(((b1 >> 7) | (b2 << 1)) & 7U);
        r->coeffs[8 * i + 6] = MLDSA44_ETA - (int32_t)((b2 >> 2) & 7U);
        r->coeffs[8 * i + 7] = MLDSA44_ETA - (int32_t)((b2 >> 5) & 7U);
    }
}

/*************************************************
* Name:        mldsa44_polyz_pack
*
* Description: Bit-pack polynomial with coefficients
*              in [-(GAMMA1 - 1), GAMMA1].
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYZ_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void mldsa44_polyz_pack(uint8_t *r, const poly *a) {
    unsigned int i;
    uint32_t t[4];

    for (i = 0; i < N / 4; ++i) {
        t[0] = MLDSA44_GAMMA1 - a->coeffs[4 * i + 0];
        t[1] = MLDSA44_GAMMA1 - a->coeffs[4 * i + 1];
        t[2] = MLDSA44_GAMMA1 - a->coeffs[4 * i + 2];
        t[3] = MLDSA44_GAMMA1 - a->coeffs[4 * i + 3];

        r[9 * i + 0]  = (uint8_t) t[0];
        r[9 * i + 1]  = (uint8_t) (t[0] >> 8);
        r[9 * i + 2]  = (uint8_t) (t[0] >> 16);
        r[9 * i + 2] |= (uint8_t) (t[1] << 2);
        r[9 * i + 3]  = (uint8_t) (t[1] >> 6);
        r[9 * i + 4]  = (uint8_t) (t[1] >> 14);
        r[9 * i + 4] |= (uint8_t) (t[2] << 4);
        r[9 * i + 5]  = (uint8_t) (t[2] >> 4);
        r[9 * i + 6]  = (uint8_t) (t[2] >> 12);
        r[9 * i + 6] |= (uint8_t) (t[3] << 6);
        r[9 * i + 7]  = (uint8_t) (t[3] >> 2);
        r[9 * i + 8]  = (uint8_t) (t[3] >> 10);
    }
}

/*************************************************
* Name:        mldsa44_polyz_unpack
*
* Description: Unpack polynomial z with coefficients
*              in [-(GAMMA1 - 1), GAMMA1].
*
* Arguments:   - poly *r: pointer to output polynomial
*              - const uint8_t *a: byte array with bit-packed polynomial
**************************************************/
void mldsa44_polyz_unpack(poly *r, const uint8_t *a) {
    unsigned int i;

    for (i = 0; i < N / 4; ++i) {
        uint32_t b0 = a[9 * i + 0];
        uint32_t b1 = a[9 * i + 1];
        uint32_t b2 = a[9 * i + 2];
        uint32_t b3 = a[9 * i + 3];
        uint32_t b4 = a[9 * i + 4];
        uint32_t b5 = a[9 * i + 5];
        uint32_t b6 = a[9 * i + 6];
        uint32_t b7 = a[9 * i + 7];
        uint32_t b8 = a[9 * i + 8];

        r->coeffs[4 * i + 0] = MLDSA44_GAMMA1 - (int32_t)((b0 | (b1 << 8) | (b2 << 16)) & 0x3FFFFU);
        r->coeffs[4 * i + 1] = MLDSA44_GAMMA1 - (int32_t)(((b2 >> 2) | (b3 << 6) | (b4 << 14)) & 0x3FFFFU);
        r->coeffs[4 * i + 2] = MLDSA44_GAMMA1 - (int32_t)(((b4 >> 4) | (b5 << 4) | (b6 << 12)) & 0x3FFFFU);
        r->coeffs[4 * i + 3] = MLDSA44_GAMMA1 - (int32_t)(((b6 >> 6) | (b7 << 2) | (b8 << 10)) & 0x3FFFFU);
    }
}

/*************************************************
* Name:        mldsa44_polyw1_pack
*
* Description: Bit-pack polynomial w1 with coefficients in [0,15] or [0,43].
*              Input coefficients are assumed to be standard representatives.
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYW1_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void mldsa44_polyw1_pack(uint8_t *r, const poly *a) {
    unsigned int i;

    for (i = 0; i < N / 4; ++i) {
        r[3 * i + 0]  = (uint8_t) a->coeffs[4 * i + 0];
        r[3 * i + 0] |= (uint8_t) (a->coeffs[4 * i + 1] << 6);
        r[3 * i + 1]  = (uint8_t) (a->coeffs[4 * i + 1] >> 2);
        r[3 * i + 1] |= (uint8_t) (a->coeffs[4 * i + 2] << 4);
        r[3 * i + 2]  = (uint8_t) (a->coeffs[4 * i + 2] >> 4);
        r[3 * i + 2] |= (uint8_t) (a->coeffs[4 * i + 3] << 2);
    }
}

#endif

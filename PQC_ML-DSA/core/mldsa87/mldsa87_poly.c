#include "mldsa87_params.h"
#include "poly_def.h"
#include "mldsa87_poly.h"
#include <stdint.h>

#if ENABLE_MLDSA_87
struct PolyFunctions const mldsa87_poly_funcs = {
    .rej_eta = mldsa87_rej_eta,
    .polyeta_pack = mldsa87_polyeta_pack,
    .polyeta_unpack = mldsa87_polyeta_unpack,
    .polyz_pack = mldsa87_polyz_pack,
    .polyz_unpack = mldsa87_polyz_unpack,
    .polyw1_pack = mldsa87_polyw1_pack
};

/*************************************************
* Name:        mldsa87_rej_eta
*
* Description: Sample uniformly random coefficients in [-ETA, ETA] by
*              performing rejection sampling on array of random bytes.
*
* Arguments:   - int32_t *a: pointer to output array (allocated)
*              - unsigned int len: number of coefficients to be sampled
*              - const uint8_t *buf: array of random bytes
*              - unsigned int buflen: length of array of random bytes
*
* Returns number of sampled coefficients. Can be smaller than len if not enough
* random bytes were given.
**************************************************/
uint32_t mldsa87_rej_eta(int32_t *a,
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
* Name:        mldsa87_polyeta_pack
*
* Description: Bit-pack polynomial with coefficients in [-ETA,ETA].
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYETA_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void mldsa87_polyeta_pack(uint8_t *r, const poly *a) {
    unsigned int i;
    uint8_t t[8];

    for (i = 0; i < N / 8; ++i) {
        t[0] = (uint8_t) (MLDSA87_ETA - a->coeffs[8 * i + 0]);
        t[1] = (uint8_t) (MLDSA87_ETA - a->coeffs[8 * i + 1]);
        t[2] = (uint8_t) (MLDSA87_ETA - a->coeffs[8 * i + 2]);
        t[3] = (uint8_t) (MLDSA87_ETA - a->coeffs[8 * i + 3]);
        t[4] = (uint8_t) (MLDSA87_ETA - a->coeffs[8 * i + 4]);
        t[5] = (uint8_t) (MLDSA87_ETA - a->coeffs[8 * i + 5]);
        t[6] = (uint8_t) (MLDSA87_ETA - a->coeffs[8 * i + 6]);
        t[7] = (uint8_t) (MLDSA87_ETA - a->coeffs[8 * i + 7]);

        r[3 * i + 0]  = (t[0] >> 0) | (t[1] << 3) | (t[2] << 6);
        r[3 * i + 1]  = (t[2] >> 2) | (t[3] << 1) | (t[4] << 4) | (t[5] << 7);
        r[3 * i + 2]  = (t[5] >> 1) | (t[6] << 2) | (t[7] << 5);
    }
}

/*************************************************
* Name:        mldsa87_polyeta_unpack
*
* Description: Unpack polynomial with coefficients in [-ETA,ETA].
*
* Arguments:   - poly *r: pointer to output polynomial
*              - const uint8_t *a: byte array with bit-packed polynomial
**************************************************/
void mldsa87_polyeta_unpack(poly *r, const uint8_t *a) {
    unsigned int i;

    for (i = 0; i < N / 8; ++i) {
        uint32_t b0 = a[3 * i + 0];
        uint32_t b1 = a[3 * i + 1];
        uint32_t b2 = a[3 * i + 2];

        r->coeffs[8 * i + 0] = MLDSA87_ETA - (int32_t)(b0 & 7U);
        r->coeffs[8 * i + 1] = MLDSA87_ETA - (int32_t)((b0 >> 3) & 7U);
        r->coeffs[8 * i + 2] = MLDSA87_ETA - (int32_t)(((b0 >> 6) | (b1 << 2)) & 7U);
        r->coeffs[8 * i + 3] = MLDSA87_ETA - (int32_t)((b1 >> 1) & 7U);
        r->coeffs[8 * i + 4] = MLDSA87_ETA - (int32_t)((b1 >> 4) & 7U);
        r->coeffs[8 * i + 5] = MLDSA87_ETA - (int32_t)(((b1 >> 7) | (b2 << 1)) & 7U);
        r->coeffs[8 * i + 6] = MLDSA87_ETA - (int32_t)((b2 >> 2) & 7U);
        r->coeffs[8 * i + 7] = MLDSA87_ETA - (int32_t)((b2 >> 5) & 7U);
    }
}

/*************************************************
* Name:        mldsa87_polyz_pack
*
* Description: Bit-pack polynomial with coefficients
*              in [-(GAMMA1 - 1), GAMMA1].
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYZ_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void mldsa87_polyz_pack(uint8_t *r, const poly *a) {
    unsigned int i;
    uint32_t t[4];

    for (i = 0; i < N / 2; ++i) {
        t[0] = MLDSA87_GAMMA1 - a->coeffs[2 * i + 0];
        t[1] = MLDSA87_GAMMA1 - a->coeffs[2 * i + 1];

        r[5 * i + 0]  = (uint8_t) (t[0]);
        r[5 * i + 1]  = (uint8_t) (t[0] >> 8);
        r[5 * i + 2]  = (uint8_t) (t[0] >> 16);
        r[5 * i + 2] |= (uint8_t) (t[1] << 4);
        r[5 * i + 3]  = (uint8_t) (t[1] >> 4);
        r[5 * i + 4]  = (uint8_t) (t[1] >> 12);
    }
}

/*************************************************
* Name:        mldsa87_polyz_unpack
*
* Description: Unpack polynomial z with coefficients
*              in [-(GAMMA1 - 1), GAMMA1].
*
* Arguments:   - poly *r: pointer to output polynomial
*              - const uint8_t *a: byte array with bit-packed polynomial
**************************************************/
void mldsa87_polyz_unpack(poly *r, const uint8_t *a) {
    unsigned int i;

    for (i = 0; i < N / 2; ++i) {
        uint32_t b0 = a[5 * i + 0];
        uint32_t b1 = a[5 * i + 1];
        uint32_t b2 = a[5 * i + 2];
        uint32_t b3 = a[5 * i + 3];
        uint32_t b4 = a[5 * i + 4];

        r->coeffs[2 * i + 0] = MLDSA87_GAMMA1 - (int32_t)((b0 | (b1 << 8) | (b2 << 16)) & 0xFFFFFU);
        r->coeffs[2 * i + 1] = MLDSA87_GAMMA1 - (int32_t)((b2 >> 4) | (b3 << 4) | (b4 << 12));
    }
}

/*************************************************
* Name:        mldsa87_polyw1_pack
*
* Description: Bit-pack polynomial w1 with coefficients in [0,15] or [0,43].
*              Input coefficients are assumed to be standard representatives.
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYW1_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void mldsa87_polyw1_pack(uint8_t *r, const poly *a) {
    unsigned int i;

    for (i = 0; i < N / 2; ++i) {
        r[i] = (uint8_t) (a->coeffs[2 * i + 0] | (a->coeffs[2 * i + 1] << 4));
    }
}
#endif

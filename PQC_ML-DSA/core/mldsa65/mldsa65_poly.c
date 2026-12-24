#include <stdint.h>
#include "mldsa65_params.h"
#include "poly_def.h"
#include "mldsa65_poly.h"

#if ENABLE_MLDSA_65
struct PolyFunctions const mldsa65_poly_funcs = {
    .rej_eta = mldsa65_rej_eta,
    .polyeta_pack = mldsa65_polyeta_pack,
    .polyeta_unpack = mldsa65_polyeta_unpack,
    .polyz_pack = mldsa65_polyz_pack,
    .polyz_unpack = mldsa65_polyz_unpack,
    .polyw1_pack = mldsa65_polyw1_pack
};

/*************************************************
* Name:        mldsa65_rej_eta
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
uint32_t mldsa65_rej_eta(int32_t *a,
		uint32_t len,
        const uint8_t *buf,
		uint32_t buflen) {
	uint32_t ctr, pos;
    uint32_t t0, t1;

    ctr = pos = 0;
    while (ctr < len && pos < buflen) {
        t0 = buf[pos] & 0x0F;
        t1 = buf[pos++] >> 4;

        if (t0 < 9) {
            a[ctr++] = 4 - t0;
        }
        if (t1 < 9 && ctr < len) {
            a[ctr++] = 4 - t1;
        }
    }

    return ctr;
}

/*************************************************
* Name:        mldsa65_polyeta_pack
*
* Description: Bit-pack polynomial with coefficients in [-ETA,ETA].
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYETA_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void mldsa65_polyeta_pack(uint8_t *r, const poly *a) {
    unsigned int i;
    uint8_t t[8];

    for (i = 0; i < N >> 1; i+=4) {
        t[0] = (uint8_t) (MLDSA65_ETA - a->coeffs[(i << 1) + 0]);
        t[1] = (uint8_t) (MLDSA65_ETA - a->coeffs[(i << 1) + 1]);
        t[2] = (uint8_t) (MLDSA65_ETA - a->coeffs[(i << 1) + 2]);
        t[3] = (uint8_t) (MLDSA65_ETA - a->coeffs[(i << 1) + 3]);
        t[4] = (uint8_t) (MLDSA65_ETA - a->coeffs[(i << 1) + 4]);
        t[5] = (uint8_t) (MLDSA65_ETA - a->coeffs[(i << 1) + 5]);
        t[6] = (uint8_t) (MLDSA65_ETA - a->coeffs[(i << 1) + 6]);
        t[7] = (uint8_t) (MLDSA65_ETA - a->coeffs[(i << 1) + 7]);
        r[i + 0] = t[0] | (t[1] << 4);
        r[i + 1] = t[2] | (t[3] << 4);
        r[i + 2] = t[4] | (t[5] << 4);
        r[i + 3] = t[6] | (t[7] << 4);
    }
}

/*************************************************
* Name:        mldsa65_polyeta_unpack
*
* Description: Unpack polynomial with coefficients in [-ETA,ETA].
*
* Arguments:   - poly *r: pointer to output polynomial
*              - const uint8_t *a: byte array with bit-packed polynomial
**************************************************/
void mldsa65_polyeta_unpack(poly *r, const uint8_t *a) {
    unsigned int i;

    for (i = 0; i < N / 2; i += 4) {
        uint32_t b0 = a[i + 0];
        uint32_t b1 = a[i + 1];
        uint32_t b2 = a[i + 2];
        uint32_t b3 = a[i + 3];

        r->coeffs[2 * i + 0] = MLDSA65_ETA - (int32_t)(b0 & 0x0FU);
        r->coeffs[2 * i + 1] = MLDSA65_ETA - (int32_t)(b0 >> 4);
        r->coeffs[2 * i + 2] = MLDSA65_ETA - (int32_t)(b1 & 0x0FU);
        r->coeffs[2 * i + 3] = MLDSA65_ETA - (int32_t)(b1 >> 4);
        r->coeffs[2 * i + 4] = MLDSA65_ETA - (int32_t)(b2 & 0x0FU);
        r->coeffs[2 * i + 5] = MLDSA65_ETA - (int32_t)(b2 >> 4);
        r->coeffs[2 * i + 6] = MLDSA65_ETA - (int32_t)(b3 & 0x0FU);
        r->coeffs[2 * i + 7] = MLDSA65_ETA - (int32_t)(b3 >> 4);
    }
}

/*************************************************
* Name:        mldsa65_polyz_pack
*
* Description: Bit-pack polynomial with coefficients
*              in [-(GAMMA1 - 1), GAMMA1].
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYZ_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void mldsa65_polyz_pack(uint8_t *r, const poly *a) {
    unsigned int i;
    uint32_t t[4];

    for (i = 0; i < N / 2; i+=2) {
        t[0] = MLDSA65_GAMMA1 - a->coeffs[2 * i + 0];
        t[1] = MLDSA65_GAMMA1 - a->coeffs[2 * i + 1];
        t[2] = MLDSA65_GAMMA1 - a->coeffs[2 * i + 2];
        t[3] = MLDSA65_GAMMA1 - a->coeffs[2 * i + 3];

        r[5 * i + 0]  = (uint8_t) (t[0]);
        r[5 * i + 1]  = (uint8_t) (t[0] >> 8);
        r[5 * i + 2]  = (uint8_t) (t[0] >> 16);
        r[5 * i + 2] |= (uint8_t) (t[1] << 4);
        r[5 * i + 3]  = (uint8_t) (t[1] >> 4);
        r[5 * i + 4]  = (uint8_t) (t[1] >> 12);
        
        r[5 * i + 5]  = (uint8_t) (t[2]);
        r[5 * i + 6]  = (uint8_t) (t[2] >> 8);
        r[5 * i + 7]  = (uint8_t) (t[2] >> 16);
        r[5 * i + 7] |= (uint8_t) (t[3] << 4);
        r[5 * i + 8]  = (uint8_t) (t[3] >> 4);
        r[5 * i + 9]  = (uint8_t) (t[3] >> 12);
    }
}

/*************************************************
* Name:        mldsa65_polyz_unpack
*
* Description: Unpack polynomial z with coefficients
*              in [-(GAMMA1 - 1), GAMMA1].
*
* Arguments:   - poly *r: pointer to output polynomial
*              - const uint8_t *a: byte array with bit-packed polynomial
**************************************************/
void mldsa65_polyz_unpack(poly *r, const uint8_t *a) {
    unsigned int i;

    for (i = 0; i < N / 2; ++i) {
        uint32_t b0 = a[5 * i + 0];
        uint32_t b1 = a[5 * i + 1];
        uint32_t b2 = a[5 * i + 2];
        uint32_t b3 = a[5 * i + 3];
        uint32_t b4 = a[5 * i + 4];

        r->coeffs[2 * i + 0] = MLDSA65_GAMMA1 - (int32_t)((b0 | (b1 << 8) | (b2 << 16)) & 0xFFFFFU);
        r->coeffs[2 * i + 1] = MLDSA65_GAMMA1 - (int32_t)((b2 >> 4) | (b3 << 4) | (b4 << 12));
    }
}

/*************************************************
* Name:        mldsa65_polyw1_pack
*
* Description: Bit-pack polynomial w1 with coefficients in [0,15] or [0,43].
*              Input coefficients are assumed to be standard representatives.
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYW1_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void mldsa65_polyw1_pack(uint8_t *r, const poly *a) {
    unsigned int i;

    for (i = 0; i < N / 2; i+=4) {
        r[i + 0] = (uint8_t) (a->coeffs[2 * i + 0] | (a->coeffs[2 * i + 1] << 4));
        r[i + 1] = (uint8_t) (a->coeffs[2 * i + 2] | (a->coeffs[2 * i + 3] << 4));
        r[i + 2] = (uint8_t) (a->coeffs[2 * i + 4] | (a->coeffs[2 * i + 5] << 4));
        r[i + 3] = (uint8_t) (a->coeffs[2 * i + 6] | (a->coeffs[2 * i + 7] << 4));
    }
}
#endif
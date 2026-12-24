#include "params.h"
#include "poly_def.h"
#include "mlkem1024_poly.h"
#include <stdint.h>

#if ENABLE_MLKEM_1024
struct PolyFunctions const mlkem1024_poly_funcs = {
    .poly_compress      = mlkem1024_poly_compress,
    .poly_decompress    = mlkem1024_poly_decompress,
    .polyvec_compress   = mlkem1024_polyvec_compress,
    .polyvec_decompress = mlkem1024_polyvec_decompress
};

static inline uint32_t compress_d5(int16_t u) {
    uint32_t x = (uint32_t)(int32_t)(u + ((u >> 15) & KYBER_Q));
    return ((((x << 5) + 1664U) * 40318U) >> 27) & 0x1FU;
}

static inline uint32_t compress_d11(int16_t u) {
    /* High 32 bits of (((u << 11) + 1664) * 1290168) -> single RV32 mulhu. */
    uint32_t x = (uint32_t)(int32_t)(u + ((u >> 15) & KYBER_Q));
    uint32_t v = (x << 11) + 1664U;
    return (uint32_t)(((uint64_t)v * 1290168U) >> 32) & 0x7FFU;
}

void mlkem1024_poly_compress(uint8_t r[], const poly *a) {
    const int16_t *c = a->coeffs;
    for (unsigned int i = 0; i < KYBER_N / 8; ++i) {
        uint32_t t0 = compress_d5(c[0]);
        uint32_t t1 = compress_d5(c[1]);
        uint32_t t2 = compress_d5(c[2]);
        uint32_t t3 = compress_d5(c[3]);
        uint32_t t4 = compress_d5(c[4]);
        uint32_t t5 = compress_d5(c[5]);
        uint32_t t6 = compress_d5(c[6]);
        uint32_t t7 = compress_d5(c[7]);
        c += 8;
        r[0] = (uint8_t)((t0 >> 0) | (t1 << 5));
        r[1] = (uint8_t)((t1 >> 3) | (t2 << 2) | (t3 << 7));
        r[2] = (uint8_t)((t3 >> 1) | (t4 << 4));
        r[3] = (uint8_t)((t4 >> 4) | (t5 << 1) | (t6 << 6));
        r[4] = (uint8_t)((t6 >> 2) | (t7 << 3));
        r += 5;
    }
}

void mlkem1024_poly_decompress(poly *r, const uint8_t a[]) {
    int16_t *c = r->coeffs;
    for (unsigned int i = 0; i < KYBER_N / 8; ++i) {
        uint32_t b0 = a[0], b1 = a[1], b2 = a[2], b3 = a[3], b4 = a[4];
        a += 5;
        uint32_t t0 = b0 & 31U;
        uint32_t t1 = ((b0 >> 5) | (b1 << 3)) & 31U;
        uint32_t t2 = (b1 >> 2) & 31U;
        uint32_t t3 = ((b1 >> 7) | (b2 << 1)) & 31U;
        uint32_t t4 = ((b2 >> 4) | (b3 << 4)) & 31U;
        uint32_t t5 = (b3 >> 1) & 31U;
        uint32_t t6 = ((b3 >> 6) | (b4 << 2)) & 31U;
        uint32_t t7 = (b4 >> 3) & 31U;
        c[0] = (int16_t)((t0 * KYBER_Q + 16U) >> 5);
        c[1] = (int16_t)((t1 * KYBER_Q + 16U) >> 5);
        c[2] = (int16_t)((t2 * KYBER_Q + 16U) >> 5);
        c[3] = (int16_t)((t3 * KYBER_Q + 16U) >> 5);
        c[4] = (int16_t)((t4 * KYBER_Q + 16U) >> 5);
        c[5] = (int16_t)((t5 * KYBER_Q + 16U) >> 5);
        c[6] = (int16_t)((t6 * KYBER_Q + 16U) >> 5);
        c[7] = (int16_t)((t7 * KYBER_Q + 16U) >> 5);
        c += 8;
    }
}

void mlkem1024_poly_compress_d11(uint8_t r[352], const poly *a) {
    const int16_t *c = a->coeffs;
    for (unsigned int j = 0; j < KYBER_N / 8; ++j) {
        uint32_t t0 = compress_d11(c[0]);
        uint32_t t1 = compress_d11(c[1]);
        uint32_t t2 = compress_d11(c[2]);
        uint32_t t3 = compress_d11(c[3]);
        uint32_t t4 = compress_d11(c[4]);
        uint32_t t5 = compress_d11(c[5]);
        uint32_t t6 = compress_d11(c[6]);
        uint32_t t7 = compress_d11(c[7]);
        c += 8;
        r[0]  = (uint8_t)(t0 >> 0);
        r[1]  = (uint8_t)((t0 >> 8) | (t1 << 3));
        r[2]  = (uint8_t)((t1 >> 5) | (t2 << 6));
        r[3]  = (uint8_t)(t2 >> 2);
        r[4]  = (uint8_t)((t2 >> 10) | (t3 << 1));
        r[5]  = (uint8_t)((t3 >> 7) | (t4 << 4));
        r[6]  = (uint8_t)((t4 >> 4) | (t5 << 7));
        r[7]  = (uint8_t)(t5 >> 1);
        r[8]  = (uint8_t)((t5 >> 9) | (t6 << 2));
        r[9]  = (uint8_t)((t6 >> 6) | (t7 << 5));
        r[10] = (uint8_t)(t7 >> 3);
        r += 11;
    }
}

void mlkem1024_poly_decompress_d11(poly *r, const uint8_t a[352]) {
    int16_t *c = r->coeffs;
    for (unsigned int j = 0; j < KYBER_N / 8; ++j) {
        uint32_t b0 = a[0], b1 = a[1], b2 = a[2], b3 = a[3];
        uint32_t b4 = a[4], b5 = a[5], b6 = a[6], b7 = a[7];
        uint32_t b8 = a[8], b9 = a[9], b10 = a[10];
        a += 11;
        uint32_t t0 = (b0 | (b1 << 8)) & 0x7FFU;
        uint32_t t1 = ((b1 >> 3) | (b2 << 5)) & 0x7FFU;
        uint32_t t2 = ((b2 >> 6) | (b3 << 2) | (b4 << 10)) & 0x7FFU;
        uint32_t t3 = ((b4 >> 1) | (b5 << 7)) & 0x7FFU;
        uint32_t t4 = ((b5 >> 4) | (b6 << 4)) & 0x7FFU;
        uint32_t t5 = ((b6 >> 7) | (b7 << 1) | (b8 << 9)) & 0x7FFU;
        uint32_t t6 = ((b8 >> 2) | (b9 << 6)) & 0x7FFU;
        uint32_t t7 = ((b9 >> 5) | (b10 << 3)) & 0x7FFU;
        c[0] = (int16_t)((t0 * KYBER_Q + 1024U) >> 11);
        c[1] = (int16_t)((t1 * KYBER_Q + 1024U) >> 11);
        c[2] = (int16_t)((t2 * KYBER_Q + 1024U) >> 11);
        c[3] = (int16_t)((t3 * KYBER_Q + 1024U) >> 11);
        c[4] = (int16_t)((t4 * KYBER_Q + 1024U) >> 11);
        c[5] = (int16_t)((t5 * KYBER_Q + 1024U) >> 11);
        c[6] = (int16_t)((t6 * KYBER_Q + 1024U) >> 11);
        c[7] = (int16_t)((t7 * KYBER_Q + 1024U) >> 11);
        c += 8;
    }
}

void mlkem1024_polyvec_compress(uint8_t r[], const polyvec *a) {
    const unsigned int k = KYBER_K;
    for (unsigned int i = 0; i < k; ++i) {
        mlkem1024_poly_compress_d11(r + i * 352U, &a->vec[i]);
    }
}

void mlkem1024_polyvec_decompress(polyvec *r, const uint8_t a[]) {
    const unsigned int k = KYBER_K;
    for (unsigned int i = 0; i < k; ++i) {
        mlkem1024_poly_decompress_d11(&r->vec[i], a + i * 352U);
    }
}
#endif

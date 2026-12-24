#include "params.h"
#include "poly_def.h"
#include "mlkem512_poly.h"
#include <stdint.h>

#if ENABLE_MLKEM_512 || ENABLE_MLKEM_768
struct PolyFunctions const mlkem512_poly_funcs = {
    .poly_compress      = mlkem512_poly_compress,
    .poly_decompress    = mlkem512_poly_decompress,
    .polyvec_compress   = mlkem512_polyvec_compress,
    .polyvec_decompress = mlkem512_polyvec_decompress
};

static inline uint32_t compress_d4(int16_t u) {
    uint32_t x = (uint32_t)(int32_t)(u + ((u >> 15) & KYBER_Q));
    return ((((x << 4) + 1665U) * 80635U) >> 28) & 0xFU;
}

static inline uint32_t compress_d10(int16_t u) {
    /* High 32 bits of (((u << 10) + 1665) * 1290167) -> single RV32 mulhu. */
    uint32_t x = (uint32_t)(int32_t)(u + ((u >> 15) & KYBER_Q));
    uint32_t v = (x << 10) + 1665U;
    return (uint32_t)(((uint64_t)v * 1290167U) >> 32) & 0x3FFU;
}

void mlkem512_poly_compress(uint8_t r[], const poly *a) {
    const int16_t *c = a->coeffs;
    for (unsigned int i = 0; i < KYBER_N / 8; ++i) {
        uint32_t t0 = compress_d4(c[0]);
        uint32_t t1 = compress_d4(c[1]);
        uint32_t t2 = compress_d4(c[2]);
        uint32_t t3 = compress_d4(c[3]);
        uint32_t t4 = compress_d4(c[4]);
        uint32_t t5 = compress_d4(c[5]);
        uint32_t t6 = compress_d4(c[6]);
        uint32_t t7 = compress_d4(c[7]);
        c += 8;
        r[0] = (uint8_t)(t0 | (t1 << 4));
        r[1] = (uint8_t)(t2 | (t3 << 4));
        r[2] = (uint8_t)(t4 | (t5 << 4));
        r[3] = (uint8_t)(t6 | (t7 << 4));
        r += 4;
    }
}

void mlkem512_poly_decompress(poly *r, const uint8_t a[]) {
    int16_t *c = r->coeffs;
    for (unsigned int i = 0; i < KYBER_N / 2; ++i) {
        uint32_t b = a[i];
        c[2 * i + 0] = (int16_t)(((b & 15U) * KYBER_Q + 8U) >> 4);
        c[2 * i + 1] = (int16_t)(((b >> 4) * KYBER_Q + 8U) >> 4);
    }
}

void mlkem512_poly_compress_d10(uint8_t r[320], const poly *a) {
    const int16_t *c = a->coeffs;
    for (unsigned int j = 0; j < KYBER_N / 4; ++j) {
        uint32_t t0 = compress_d10(c[0]);
        uint32_t t1 = compress_d10(c[1]);
        uint32_t t2 = compress_d10(c[2]);
        uint32_t t3 = compress_d10(c[3]);
        c += 4;
        r[0] = (uint8_t)(t0 >> 0);
        r[1] = (uint8_t)((t0 >> 8) | (t1 << 2));
        r[2] = (uint8_t)((t1 >> 6) | (t2 << 4));
        r[3] = (uint8_t)((t2 >> 4) | (t3 << 6));
        r[4] = (uint8_t)(t3 >> 2);
        r += 5;
    }
}

void mlkem512_poly_decompress_d10(poly *r, const uint8_t a[320]) {
    int16_t *c = r->coeffs;
    for (unsigned int j = 0; j < KYBER_N / 4; ++j) {
        uint32_t b0 = a[0], b1 = a[1], b2 = a[2], b3 = a[3], b4 = a[4];
        a += 5;
        uint32_t t0 = (b0 | (b1 << 8)) & 0x3FFU;
        uint32_t t1 = ((b1 >> 2) | (b2 << 6)) & 0x3FFU;
        uint32_t t2 = ((b2 >> 4) | (b3 << 4)) & 0x3FFU;
        uint32_t t3 = ((b3 >> 6) | (b4 << 2)) & 0x3FFU;
        c[0] = (int16_t)((t0 * KYBER_Q + 512U) >> 10);
        c[1] = (int16_t)((t1 * KYBER_Q + 512U) >> 10);
        c[2] = (int16_t)((t2 * KYBER_Q + 512U) >> 10);
        c[3] = (int16_t)((t3 * KYBER_Q + 512U) >> 10);
        c += 4;
    }
}

void mlkem512_polyvec_compress(uint8_t r[], const polyvec *a) {
    const unsigned int k = KYBER_K;
    for (unsigned int i = 0; i < k; ++i) {
        mlkem512_poly_compress_d10(r + i * 320U, &a->vec[i]);
    }
}

void mlkem512_polyvec_decompress(polyvec *r, const uint8_t a[]) {
    const unsigned int k = KYBER_K;
    for (unsigned int i = 0; i < k; ++i) {
        mlkem512_poly_decompress_d10(&r->vec[i], a + i * 320U);
    }
}
#endif

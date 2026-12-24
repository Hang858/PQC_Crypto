#ifndef MLKEM_POLY_DEF_H
#define MLKEM_POLY_DEF_H

#include <stdint.h>
#include "params.h"

#if defined(__GNUC__) || defined(__clang__)
#define MLKEM_ALIGN4 __attribute__((aligned(4)))
#else
#define MLKEM_ALIGN4
#endif

/*
 * Elements of R_q = Z_q[X]/(X^n + 1).
 * 4-byte aligned so 256 x int16_t (512 B) transfers cleanly as 128 x uint32_t.
 */
typedef struct {
    int16_t coeffs[KYBER_N] MLKEM_ALIGN4;
} poly;

typedef struct {
    poly *vec;
} polyvec;

struct PolyFunctions {
    void (*poly_compress)(uint8_t r[], const poly *a);
    void (*poly_decompress)(poly *r, const uint8_t a[]);
    void (*polyvec_compress)(uint8_t r[], const polyvec *a);
    void (*polyvec_decompress)(polyvec *r, const uint8_t a[]);
};

#endif

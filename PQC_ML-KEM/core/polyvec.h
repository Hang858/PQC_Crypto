#ifndef POLYVEC_H
#define POLYVEC_H
#include "params.h"
#include "poly.h"
#include <stdint.h>

#define f_polyvec_compress(r, a)       polyfuncs[g_curr_level]->polyvec_compress(r, a)
#define f_polyvec_decompress(r, a)     polyfuncs[g_curr_level]->polyvec_decompress(r, a)

polyvec *alloc_polyvec(uint8_t count);
void free_polyvec(polyvec *pv, uint8_t count);

void polyvec_tobytes(uint8_t r[], const polyvec *a);
void polyvec_frombytes(polyvec *r, const uint8_t a[]);

void polyvec_ntt(polyvec *r);
void polyvec_invntt_tomont(polyvec *r);

void polyvec_basemul_acc_montgomery(poly *r, const polyvec *a, const polyvec *b);

void polyvec_reduce(polyvec *r);

void polyvec_add(polyvec *r, const polyvec *a, const polyvec *b);

#endif

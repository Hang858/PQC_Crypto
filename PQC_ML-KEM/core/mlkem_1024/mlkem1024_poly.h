#ifndef MLKEM1024_POLY_H
#define MLKEM1024_POLY_H

#include "poly_def.h"
#include <stdint.h>

extern struct PolyFunctions const mlkem1024_poly_funcs;

void mlkem1024_poly_compress(uint8_t r[], const poly *a);
void mlkem1024_poly_decompress(poly *r, const uint8_t a[]);
void mlkem1024_poly_compress_d11(uint8_t r[352], const poly *a);
void mlkem1024_poly_decompress_d11(poly *r, const uint8_t a[352]);
void mlkem1024_polyvec_compress(uint8_t r[], const polyvec *a);
void mlkem1024_polyvec_decompress(polyvec *r, const uint8_t a[]);

#endif

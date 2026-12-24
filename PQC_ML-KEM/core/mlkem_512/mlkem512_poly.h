#ifndef MLKEM512_POLY_H
#define MLKEM512_POLY_H

#include "poly_def.h"
#include <stdint.h>

extern struct PolyFunctions const mlkem512_poly_funcs;

void mlkem512_poly_compress(uint8_t r[], const poly *a);
void mlkem512_poly_decompress(poly *r, const uint8_t a[]);
void mlkem512_poly_compress_d10(uint8_t r[320], const poly *a);
void mlkem512_poly_decompress_d10(poly *r, const uint8_t a[320]);
void mlkem512_polyvec_compress(uint8_t r[], const polyvec *a);
void mlkem512_polyvec_decompress(polyvec *r, const uint8_t a[]);

#endif

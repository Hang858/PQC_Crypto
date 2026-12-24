#ifndef MLDSA87_POLY_H
#define MLDSA87_POLY_H

#include <stdint.h>
#include "params.h"
#include "poly.h"

extern struct PolyFunctions const mldsa87_poly_funcs;

extern uint32_t mldsa87_rej_eta(int32_t *a, uint32_t len, const uint8_t *buf, uint32_t buflen);

void mldsa87_polyeta_pack(uint8_t *r, const poly *a);
void mldsa87_polyeta_unpack(poly *r, const uint8_t *a);

void mldsa87_polyz_pack(uint8_t *r, const poly *a);
void mldsa87_polyz_unpack(poly *r, const uint8_t *a);

void mldsa87_polyw1_pack(uint8_t *r, const poly *a);

#endif

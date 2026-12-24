#ifndef MLDSA65_POLY_H
#define MLDSA65_POLY_H

#include <stdint.h>
#include "params.h"
#include "poly.h"

extern struct PolyFunctions const mldsa65_poly_funcs;

extern uint32_t mldsa65_rej_eta(int32_t *a, uint32_t len, const uint8_t *buf, uint32_t buflen);

void mldsa65_polyeta_pack(uint8_t *r, const poly *a);
void mldsa65_polyeta_unpack(poly *r, const uint8_t *a);

void mldsa65_polyz_pack(uint8_t *r, const poly *a);
void mldsa65_polyz_unpack(poly *r, const uint8_t *a);

void mldsa65_polyw1_pack(uint8_t *r, const poly *a);

#endif

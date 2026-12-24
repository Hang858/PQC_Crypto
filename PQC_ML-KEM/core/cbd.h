#ifndef CBD_H
#define CBD_H

#include <stdint.h>
#include "poly_def.h"

void poly_cbd_eta1(poly *r, const uint8_t buf[]);
void poly_cbd_eta2(poly *r, const uint8_t buf[]);

/* Samples eta1 noise directly into canonical [0, Q-1] for hardware NTT input. */
void poly_cbd_eta1_modq(poly *r, const uint8_t buf[]);

/* Fuses r[i] = (r[i] + cbd2(buf)[i]) mod Q (input r[i] in [0, Q-1], output in [0, Q-1]). */
void poly_add_cbd_eta2(poly *r, const uint8_t buf[]);

/* Fuses r[i] = (r[i] + cbd2(buf)[i] + frommsg(msg)[i]) mod Q (input r[i] in [0, Q-1]). */
void poly_add_cbd_eta2_frommsg(poly *r, const uint8_t buf[], const uint8_t msg[32]);

#endif

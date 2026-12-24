#ifndef MLDSA_POLY_DEF_H
#define MLDSA_POLY_DEF_H

#include "params.h"
#include <stdint.h>

typedef struct {
    int32_t coeffs[N];
} poly;

struct PolyFunctions {
    uint32_t (*rej_eta)(int32_t *a, uint32_t len, const uint8_t *buf, uint32_t buflen);
    void (*polyeta_pack)(uint8_t *r, const poly *a);
    void (*polyeta_unpack)(poly *r, const uint8_t *a);
    void (*polyz_pack)(uint8_t *r, const poly *a);
    void (*polyz_unpack)(poly *r, const uint8_t *a);
    void (*polyw1_pack)(uint8_t *r, const poly *a);
};

#endif

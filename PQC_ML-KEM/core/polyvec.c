#include <stdint.h>
#include <stdlib.h>
#include "malloc.h"
#include "params.h"
#include "poly.h"
#include "polyvec.h"
#include "reduce.h"
#include "verify.h"
#include "operator_interface.h"

polyvec *alloc_polyvec(uint8_t count) {
    polyvec *pv = (polyvec *)malloc(count * sizeof(polyvec));
    if (pv == NULL) {
        return NULL;
    }
    for (uint8_t i = 0; i < count; ++i) {
        pv[i].vec = (poly *)malloc(KYBER_K * sizeof(poly));
        if (pv[i].vec == NULL) {
            for (uint8_t j = 0; j < i; ++j) {
                free(pv[j].vec);
            }
            free(pv);
            return NULL;
        }
    }
    return pv;
}

void free_polyvec(polyvec *pv, uint8_t count) {
    if (pv != NULL) {
        for (uint8_t i = 0; i < count; ++i) {
            free(pv[i].vec);
            pv[i].vec = NULL;
        }
        free(pv);
    }
}

void polyvec_tobytes(uint8_t r[], const polyvec *a) {
    const unsigned int k = KYBER_K;
    for (unsigned int i = 0; i < k; ++i) {
        poly_tobytes(r + i * KYBER_POLYBYTES, &a->vec[i]);
    }
}

void polyvec_frombytes(polyvec *r, const uint8_t a[]) {
    const unsigned int k = KYBER_K;
    for (unsigned int i = 0; i < k; ++i) {
        poly_frombytes(&r->vec[i], a + i * KYBER_POLYBYTES);
    }
}

void polyvec_ntt(polyvec *r) {
    const unsigned int k = KYBER_K;
    for (unsigned int i = 0; i < k; ++i) {
        poly_ntt(&r->vec[i]);
    }
}

void polyvec_invntt_tomont(polyvec *r) {
    const unsigned int k = KYBER_K;
    for (unsigned int i = 0; i < k; ++i) {
        poly_invntt_tomont(&r->vec[i]);
    }
}

void polyvec_basemul_acc_montgomery(poly *r, const polyvec *a, const polyvec *b) {
    const unsigned int k = KYBER_K;

    for (unsigned int i = 0; i < k; ++i) {
        uint32_t res_slot = (i == 0U) ? 2U : 3U;
        OP_ntt_load(0U, a->vec[i].coeffs);
        OP_ntt_load(1U, b->vec[i].coeffs);
        OP_ntt_op(OP_NTT_PWM7, 0U, 1U, res_slot, 0);
        if (i > 0U) {
            OP_ntt_op(OP_NTT_ADD, 3U, 2U, 2U, 0);
        }
    }
    OP_ntt_store(r->coeffs, 2U);
}

void polyvec_reduce(polyvec *r) {
    const unsigned int k = KYBER_K;
    for (unsigned int i = 0; i < k; ++i) {
        poly_reduce(&r->vec[i]);
    }
}

void polyvec_add(polyvec *r, const polyvec *a, const polyvec *b) {
    const unsigned int k = KYBER_K;
    for (unsigned int i = 0; i < k; ++i) {
        poly_add(&r->vec[i], &a->vec[i], &b->vec[i]);
    }
}

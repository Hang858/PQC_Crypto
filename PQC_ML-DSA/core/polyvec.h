#ifndef POLYVEC_H
#define POLYVEC_H
#include "params.h"
#include "poly.h"
#include <stdint.h>

/* Vectors of polynomials of length L */
typedef struct {
    poly *vec;
} polyvecl;

extern polyvecl *alloc_polyvecl(uint8_t count);
extern void copy_polyvecl(polyvecl *dest, const polyvecl *src, uint8_t count);
extern void free_polyvecl(polyvecl *v, uint8_t count);

void polyvecl_uniform_eta(polyvecl *v, const uint8_t seed[], uint16_t nonce);

void polyvecl_uniform_gamma1(polyvecl *v, const uint8_t seed[], uint16_t nonce);

void polyvecl_reduce(polyvecl *v);

void polyvecl_add(polyvecl *w, const polyvecl *u, const polyvecl *v);

void polyvecl_ntt(polyvecl *v);
void polyvecl_invntt_tomont(polyvecl *v);
void polyvecl_pointwise_poly_montgomery(polyvecl *r, const poly *a, const polyvecl *v);
void polyvecl_pointwise_acc_montgomery(poly *w,
        const polyvecl *u,
        const polyvecl *v);


int polyvecl_chknorm(const polyvecl *v, int32_t B);



/* Vectors of polynomials of length K */
typedef struct {
    poly *vec;
} polyveck;

extern polyveck *alloc_polyveck(uint8_t count);
extern void free_polyveck(polyveck *v, uint8_t count);

void polyveck_uniform_eta(polyveck *v, const uint8_t seed[], uint16_t nonce);

void polyveck_reduce(polyveck *v);
void polyveck_caddq(polyveck *v);

void polyveck_add(polyveck *w, const polyveck *u, const polyveck *v);
void polyveck_sub(polyveck *w, const polyveck *u, const polyveck *v);
void polyveck_shiftl(polyveck *v);

void polyveck_ntt(polyveck *v);
void polyveck_invntt_tomont(polyveck *v);
void polyveck_pointwise_poly_montgomery(polyveck *r, const poly *a, const polyveck *v);

int polyveck_chknorm(const polyveck *v, int32_t B);

void polyveck_power2round(polyveck *v1, polyveck *v0, const polyveck *v);
void polyveck_decompose(polyveck *v1, polyveck *v0, const polyveck *v);
unsigned int polyveck_make_hint(polyveck *h,
        const polyveck *v0,
        const polyveck *v1);
void polyveck_use_hint(polyveck *w, const polyveck *v, const polyveck *h);

void polyveck_pack_w1(uint8_t r[], const polyveck *w1);

void polyvec_matrix_expand(polyvecl mat[], const uint8_t rho[]);

void polyvec_matrix_pointwise_montgomery(polyveck *t, const polyvecl mat[], const polyvecl *v);

#endif

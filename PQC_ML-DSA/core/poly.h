#ifndef POLY_H
#define POLY_H
#include "params.h"
#include "poly_def.h"
#include "fips202.h"
#include <stddef.h>
#include <stdint.h>

extern struct PolyFunctions const* polyfuncs[];

#define f_rej_eta(a, len, buf, buflen)          polyfuncs[g_curr_level]->rej_eta((a), (len), (buf), (buflen))
#define f_polyeta_pack(r, a)                    polyfuncs[g_curr_level]->polyeta_pack((r), (a))
#define f_polyeta_unpack(r, a)                  polyfuncs[g_curr_level]->polyeta_unpack((r), (a))
#define f_polyz_pack(r, a)                      polyfuncs[g_curr_level]->polyz_pack((r), (a))
#define f_polyz_unpack(r, a)                    polyfuncs[g_curr_level]->polyz_unpack((r), (a))
#define f_polyw1_pack(r, a)                     polyfuncs[g_curr_level]->polyw1_pack((r), (a))

void mldsa_zeroize(void *ptr, size_t len);

void poly_reduce(poly *a);
void poly_caddq(poly *a);
void poly_freeze(poly *a);

void poly_add(poly *c, const poly *a, const poly *b);
void poly_sub(poly *c, const poly *a, const poly *b);
void poly_sub_freeze(poly *out, const poly *a, const poly *b);
void poly_shiftl(poly *a);

void poly_ntt(poly *in, poly *out);
void poly_invntt_tomont(poly *a);
void poly_pointwise_montgomery(poly *c, const poly *a, const poly *b);

void poly_power2round(poly *a1, poly *a0, const poly *a);
void poly_decompose(poly *a1, poly *a0, const poly *a);
unsigned int poly_make_hint_packed(uint8_t *indices, unsigned int offset,
        const poly *a0, const uint8_t a1[N]);
unsigned int poly_add_make_hint_packed(uint8_t *indices, unsigned int offset,
        const poly *a, const poly *b, const uint8_t a1[N]);
unsigned int poly_add_make_hint_bits(uint8_t bits[N / 8], unsigned int offset,
        const poly *a, const poly *b, const uint8_t a1[N]);
unsigned int poly_make_hint(poly *h, const poly *a0, const poly *a1);
void poly_use_hint(poly *b, const poly *a, const poly *h);

/* Fused single-pass DLM helpers eliminating redundant passes and indirect calls */
void poly_caddq_power2round_pack(uint8_t *pk_t1, uint8_t *sk_t0,
        const poly *t, const poly *s2);
void poly_caddq_decompose_pack_w1(uint8_t *sig_w1, uint8_t *w1_compact,
        poly *w0, const poly *w);
void poly_caddq_use_hint_pack_w1(uint8_t *buf_w1, const poly *w, const poly *h);
int poly_add_reduce_chknorm(poly *out, const poly *a, const poly *b, int32_t bound);
int poly_sub_reduce_chknorm(poly *out, const poly *a, const poly *b, int32_t bound);
int poly_reduce_chknorm(poly *a, int32_t bound);

int poly_chknorm(const poly *a, int32_t B);
void poly_uniform(poly *a,
        const uint8_t seed[SEEDBYTES],
        uint16_t nonce);
void poly_uniform_eta(poly *a,
        const uint8_t seed[CRHBYTES],
        uint16_t nonce);
void poly_uniform_gamma1(poly *a,
        const uint8_t seed[CRHBYTES],
        uint16_t nonce);
void poly_challenge(poly *c, const uint8_t seed[]);

/* Scratch-buffer variants for callers keeping large sampling buffers off the stack
 * (buf must be 4-byte aligned: >=844 B for uniform, >=136 B for eta/challenge, >=680 B for gamma1). */
int poly_uniform_buf(poly *a,
        uint8_t *buf,
        const uint8_t seed[SEEDBYTES],
        uint16_t nonce);
int poly_uniform_eta_buf(poly *a,
        uint8_t *buf,
        const uint8_t seed[CRHBYTES],
        uint16_t nonce);
int poly_uniform_gamma1_buf(poly *a,
        uint8_t *buf,
        const uint8_t seed[CRHBYTES],
        uint16_t nonce);
int poly_challenge_buf(poly *c,
        uint8_t *buf,
        shake256incctx *state,
        const uint8_t seed[]);

void polyt1_pack(uint8_t *r, const poly *a);
void polyt1_unpack(poly *r, const uint8_t *a);

void polyt0_pack(uint8_t *r, const poly *a);
void polyt0_unpack(poly *r, const uint8_t *a);

#endif

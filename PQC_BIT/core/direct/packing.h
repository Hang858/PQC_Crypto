/*
 * Copyright (c) 2026 Hang Zhang.
 * Wire-format bit-packing & Rice/unary signature codec interface.
 */
#ifndef BIT_INTERNAL_PACKING_H
#define BIT_INTERNAL_PACKING_H

#include "poly.h"

#define pack_pk    BIT_NAMESPACE(pack_pk)
#define unpack_pk  BIT_NAMESPACE(unpack_pk)
#define pack_sk    BIT_NAMESPACE(pack_sk)
#define unpack_sk  BIT_NAMESPACE(unpack_sk)
#define pack_sig   BIT_NAMESPACE(pack_sig)
#define unpack_sig        BIT_NAMESPACE(unpack_sig)
#define unpack_sig_verify BIT_NAMESPACE(unpack_sig_verify)

void pack_pk(unsigned char *pk, const unsigned char *seed_A, const polyveck *public_vector);
int unpack_pk(unsigned char *seed_A, polyveck *public_vector, const unsigned char *pk);

void pack_sk(unsigned char *sk, const unsigned char *seed_A, const polyveck *public_vector,
             const unsigned char *prf_key, const unsigned char *tr, const polyvecl *s_0,
             const polyveck *e);
int unpack_sk(unsigned char *seed_A, polyveck *public_vector, unsigned char *prf_key,
              unsigned char *tr, polyvecl *s_0, polyveck *e, const unsigned char *sk);

int pack_sig(unsigned char *sig, const polyvecm1 *z1, const polyveck *h,
             const unsigned char *challenge);
int unpack_sig(polyvecm1 *z1, polyveck *h, unsigned char *challenge, const unsigned char *sig);
int unpack_sig_verify(polyvecm1 *z1, polyveck *h, unsigned char *challenge,
                      const unsigned char *sig);


#define bit_pack_sig_checked BIT_NAMESPACE(pack_sig_checked)
int bit_pack_sig_checked(uint8_t *sig, const polyvecm1 *z1, const polyveck *h,
                         const uint8_t *challenge);
#endif /* BIT_INTERNAL_PACKING_H */

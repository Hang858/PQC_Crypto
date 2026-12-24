/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Public API for BiT (FIPS-204-style stateless internal API + RNG-backed API).
 *
 * Buffer Sizing & Compatibility:
 * - Output buffers MUST be sized using BIT_PUBLICKEYBYTES, BIT_SECRETKEYBYTES,
 *   and BIT_SIGNBYTES from params.h (no separate capacity parameter is taken).
 * - Only bit_sig_keygen and bit_sig_sign (and offline bit_sig_sign_precompute
 *   in precomp.h) reference bit_randombytes. Callers linking only
 *   bit_verify_internal, bit_sig_verify, bit_keygen_internal, or
 *   bit_sign_internal do NOT need to provide bit_randombytes.
 * - Wire format is NGCC Q_s = 2^80 domain-separated (BIT_WIRE_FORMAT_VERSION=2)
 *   and is NOT interoperable with legacy pre-hardened BiT / BiT-compact v1
 *   keys or signatures, even on 256/512 parameter sets with matching byte sizes.
 */
#ifndef BIT_API_H
#define BIT_API_H

#include <stddef.h>
#include <stdint.h>
#include "params.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Platform / adapter entropy hook (returns 0 on success, -1 on failure).
 * Provided by adapters/ngcc_iccs/ngcc_adapter.c for NGCC competition builds,
 * or by OS / MCU TRNG in production deployments. */
#include "randombytes.h"

/* Stateless deterministic internal API (zero global RNG state). */
#define bit_keygen_internal BIT_NAMESPACE(keygen_internal)
int bit_keygen_internal(uint8_t pk[BIT_PUBLICKEYBYTES], uint8_t sk[BIT_SECRETKEYBYTES],
                        const uint8_t xi[BIT_SEEDBYTES]);

#define bit_sign_internal BIT_NAMESPACE(sign_internal)
int bit_sign_internal(uint8_t sig[BIT_SIGNBYTES], size_t *siglen, const uint8_t *m, size_t mlen,
                      const uint8_t sk[BIT_SECRETKEYBYTES], const uint8_t rnd[BIT_RND_BYTES]);

#define bit_verify_internal BIT_NAMESPACE(verify_internal)
int bit_verify_internal(const uint8_t *sig, size_t siglen, const uint8_t *m, size_t mlen,
                        const uint8_t pk[BIT_PUBLICKEYBYTES]);

/* Standard hedged RNG-backed API (calls bit_randombytes once per KeyGen/Sign). */
#define bit_sig_keygen BIT_NAMESPACE(sig_keygen)
int bit_sig_keygen(unsigned char *pk, unsigned long long *pk_len_bytes, unsigned char *sk,
                   unsigned long long *sk_len_bytes);

#define bit_sig_sign BIT_NAMESPACE(sig_sign)
int bit_sig_sign(const unsigned char *sk, unsigned long long sk_len_bytes, const unsigned char *m,
                 unsigned long long mlen, unsigned char *sig, unsigned long long *sig_len_bytes);

#define bit_sig_verify BIT_NAMESPACE(sig_verify)
int bit_sig_verify(const unsigned char *sig, unsigned long long siglen, const unsigned char *m,
                   unsigned long long mlen, const unsigned char *pk,
                   unsigned long long pk_len_bytes);

#ifdef __cplusplus
}
#endif

#endif /* BIT_API_H */

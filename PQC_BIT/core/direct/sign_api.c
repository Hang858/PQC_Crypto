/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Hedged RNG-backed KeyGen and Sign wrappers (bit_sig_keygen & bit_sig_sign).
 * Isolated in its own compilation unit so callers that only use the stateless
 * internal API (bit_*_internal) or bit_sig_verify do not pull in bit_randombytes.
 */
#include <stddef.h>
#include <stdint.h>

#include "bit_core_api.h"
#include "ct.h"

int bit_sig_keygen(unsigned char *pk, unsigned long long *pk_len_bytes, unsigned char *sk,
                   unsigned long long *sk_len_bytes)
{
    unsigned char xi[BIT_SEEDBYTES];
    int status;

    if (pk_len_bytes != NULL)
        *pk_len_bytes = 0;
    if (sk_len_bytes != NULL)
        *sk_len_bytes = 0;
    if (pk == NULL || sk == NULL || pk_len_bytes == NULL || sk_len_bytes == NULL)
        return -1;

    if (bit_randombytes(xi, sizeof(xi)) != 0) {
        bit_zeroize(xi, sizeof(xi));
        return -1;
    }
    status = bit_keygen_internal(pk, sk, xi);
    bit_zeroize(xi, sizeof(xi));
    if (status == 0) {
        *pk_len_bytes = BIT_PUBLICKEYBYTES;
        *sk_len_bytes = BIT_SECRETKEYBYTES;
    }
    return status;
}

int bit_sig_sign(const unsigned char *sk, unsigned long long sk_len_bytes, const unsigned char *m,
                 unsigned long long mlen, unsigned char *sig, unsigned long long *sig_len_bytes)
{
    unsigned char rnd[BIT_RND_BYTES];
    size_t outlen = 0;
    int status;

    if (sig_len_bytes != NULL)
        *sig_len_bytes = 0;
    if (sk == NULL || (m == NULL && mlen != 0) || sig == NULL || sig_len_bytes == NULL || sk_len_bytes != BIT_SECRETKEYBYTES ||
        mlen > SIZE_MAX - BIT_TRBYTES)
        return -1;
    if (bit_randombytes(rnd, sizeof(rnd)) != 0) {
        bit_zeroize(rnd, sizeof(rnd));
        return -1;
    }
    status = bit_sign_internal(sig, &outlen, m, (size_t)mlen, sk, rnd);
    bit_zeroize(rnd, sizeof(rnd));
    if (status == 0)
        *sig_len_bytes = (unsigned long long)outlen;
    return status;
}


/* Exercise the fixed profile through the existing PQC_BIT public API. */
#include "api.h"
#include "operator_interface.h"

#include <stdio.h>
#include <string.h>

#include "api_input_checks.h"

static unsigned requests;
static int fail_rng;
static int request_size;

int OP_trng(void *out, int bytes)
{
    ++requests;
    request_size = bytes;
    memset(out, 0x51, (size_t)bytes);
    return fail_rng ? OP_FAILURE : OP_SUCCESS;
}

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
    unsigned char pk[BIT_PUBLICKEYBYTES], sk[BIT_SECRETKEYBYTES], sig[BIT_SIGNBYTES];
    unsigned char msg[64] = {3};
    unsigned long long pl, sl, zl;

    CHECK(test_api_input_validation() == 0 && requests == 0);
    CHECK(sig_get_pk_len_bytes() == sizeof(pk) && sig_get_sk_len_bytes() == sizeof(sk));
    CHECK(sig_get_sn_len_bytes() == sizeof(sig));
    CHECK(sig_keygen(pk, &pl, sk, &sl) == 0 && pl == sizeof(pk) && sl == sizeof(sk));
    CHECK(requests == 1 && request_size == BIT_SEEDBYTES);
    CHECK(sig_sign(sk, sl, msg, sizeof(msg), sig, &zl) == 0 && zl == sizeof(sig));
    CHECK(requests == 2 && request_size == BIT_RND_BYTES);
    CHECK(sig_verify(pk, pl, sig, zl, msg, sizeof(msg)) == 0 && requests == 2);

    msg[0] ^= 1;
    CHECK(sig_verify(pk, pl, sig, zl, msg, sizeof(msg)) != 0);
    msg[0] ^= 1;
    sig[0] ^= 1;
    CHECK(sig_verify(pk, pl, sig, zl, msg, sizeof(msg)) != 0);
    CHECK(sig_sign(sk, sl, NULL, 0, sig, &zl) == 0);
    CHECK(sig_verify(pk, pl, sig, zl, NULL, 0) == 0);

    fail_rng = 1;
    CHECK(sig_sign(sk, sl, msg, sizeof(msg), sig, &zl) != 0 && zl == 0);
    CHECK(sig_keygen(pk, &pl, sk, &sl) != 0 && pl == 0 && sl == 0);
    unsigned char entropy[32];
    unsigned char zero[32] = {0};
    CHECK(bit_randombytes(entropy, sizeof(entropy)) != 0 && memcmp(entropy, zero, sizeof(zero)) == 0);
    puts("PASS: BiT-fixed std/128 API, tampering and entropy failures");
    return 0;
}

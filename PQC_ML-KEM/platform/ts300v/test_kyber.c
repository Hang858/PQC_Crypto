#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "mem/malloc.h"
#include "operator_interface.h"
#include "params.h"
#include "poly_def.h"

#ifndef USE_UART_MAIN
#define USE_UART_MAIN   0
#endif

#if USE_UART_MAIN == 1

#include "uart_test_interface.h"
#include "uart.h"

int main(void)
{
    UART_Process();
    return 0;
}
#else

#ifndef NTESTS
#define NTESTS          100
#endif

#ifndef SEC_LEVEL
#define SEC_LEVEL       MLKEM_512
#endif

#define F               1

#include "smartchip_sdk_soc.h"
uint32_t start, end, time1, time2, time3;
uint32_t max_heap0, max_heap1, max_heap2, max_heap3;

static uint8_t g_pk[1568] MLKEM_ALIGN4;
static uint8_t g_sk[3168] MLKEM_ALIGN4;
static uint8_t g_ct[1568] MLKEM_ALIGN4;

static int test_keys(void)
{
    uint8_t key_a[KYBER_SSBYTES];
    uint8_t key_b[KYBER_SSBYTES];

    reset_max_heap_usage();
    start = __get_rv_cycle();
    MLKEM_crypto_kem_keypair(SEC_LEVEL, g_pk, g_sk);
    end = __get_rv_cycle();
    time1 += (end - start) / F;
    max_heap1 = get_max_heap_usage();

    reset_max_heap_usage();
    start = __get_rv_cycle();
    MLKEM_crypto_kem_enc(SEC_LEVEL, g_ct, key_b, g_pk);
    end = __get_rv_cycle();
    time2 += (end - start) / F;
    max_heap2 = get_max_heap_usage();

    reset_max_heap_usage();
    start = __get_rv_cycle();
    MLKEM_crypto_kem_dec(SEC_LEVEL, key_a, g_ct, g_sk);
    end = __get_rv_cycle();
    time3 += (end - start) / F;
    max_heap3 = get_max_heap_usage();

    if (memcmp(key_a, key_b, KYBER_SSBYTES)) {
        printf("ERROR keys\n");
        return 1;
    }
    return 0;
}

static int test_invalid_sk_a(void)
{
    uint8_t key_a[KYBER_SSBYTES];
    uint8_t key_b[KYBER_SSBYTES];

    MLKEM_crypto_kem_keypair(SEC_LEVEL, g_pk, g_sk);
    MLKEM_crypto_kem_enc(SEC_LEVEL, g_ct, key_b, g_pk);
    OP_trng(g_sk, KYBER_SECRETKEYBYTES);
    MLKEM_crypto_kem_dec(SEC_LEVEL, key_a, g_ct, g_sk);

    if (!memcmp(key_a, key_b, KYBER_SSBYTES)) {
        printf("ERROR invalid sk\n");
        return 1;
    }
    return 0;
}

static int test_invalid_ciphertext(void)
{
    uint8_t key_a[KYBER_SSBYTES];
    uint8_t key_b[KYBER_SSBYTES];
    uint8_t b;
    size_t pos;

    do {
        OP_trng(&b, sizeof(uint8_t));
    } while (!b);
    OP_trng((uint8_t *)&pos, sizeof(size_t));

    MLKEM_crypto_kem_keypair(SEC_LEVEL, g_pk, g_sk);
    MLKEM_crypto_kem_enc(SEC_LEVEL, g_ct, key_b, g_pk);
    g_ct[pos % KYBER_CIPHERTEXTBYTES] ^= b;
    MLKEM_crypto_kem_dec(SEC_LEVEL, key_a, g_ct, g_sk);

    if (!memcmp(key_a, key_b, KYBER_SSBYTES)) {
        printf("ERROR invalid ciphertext\n");
        return 1;
    }
    return 0;
}

int main(void)
{
    unsigned int i;
    int r;

    g_curr_level = SEC_LEVEL;
    MLKEM_init();

    for (i = 0; i < NTESTS; ++i) {
        r = test_keys();
        if (r) {
            printf("Error\n");
            return 1;
        }
    }
    if (test_invalid_sk_a() || test_invalid_ciphertext()) {
        printf("Error invalid\n");
        return 1;
    }

    printf("ML-KEM level=%d rounds=%u kg=%lu enc=%lu dec=%lu\n",
           (int)SEC_LEVEL, (unsigned)NTESTS,
           (unsigned long)(time1 / NTESTS),
           (unsigned long)(time2 / NTESTS),
           (unsigned long)(time3 / NTESTS));
    return 0;
}
#endif

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "malloc.h"
#include "api.h"
#include "scloudplus_params.h"
#include "smartchip_sdk_soc.h"

#ifndef USE_UART_MAIN
#define USE_UART_MAIN 0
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

#ifndef SCLOUD_BENCH_ROUNDS
#define SCLOUD_BENCH_ROUNDS 1
#endif

typedef struct {
    int status;
    uint32_t rounds;
    uint64_t kg_cycles;
    uint64_t enc_cycles;
    uint64_t dec_cycles;
    uint32_t heap_caller;
    uint32_t heap_kg;
    uint32_t heap_enc;
    uint32_t heap_dec;
} scloud_level_result_t;

volatile scloud_level_result_t g_scloud_results[3];

__attribute__((noinline)) void scloud_bench_done(void)
{
    __asm__ volatile("" ::: "memory");
}

static int run_level(scloudplus_level_t level, volatile scloud_level_result_t *res)
{
    const scloudplus_params_t *params = SCLOUDPLUS_get_params(level);
    uint8_t *pk = NULL;
    uint8_t *sk = NULL;
    uint8_t *ct = NULL;
    uint8_t ss1[32] = {0};
    uint8_t ss2[32] = {0};
    uint8_t ss3[32] = {0};
    uint64_t kg_tot = 0, enc_tot = 0, dec_tot = 0;
    uint32_t h_kg = 0, h_enc = 0, h_dec = 0;
    int rc = -1;

    if (params == NULL) {
        return -1;
    }

    reset_max_heap_usage();
    pk = (uint8_t *)malloc(params->publickeybytes);
    sk = (uint8_t *)malloc(params->secretkeybytes);
    ct = (uint8_t *)malloc(params->ciphertextbytes);
    if (pk == NULL || sk == NULL || ct == NULL) {
        rc = -2;
        goto cleanup;
    }
    res->heap_caller = (uint32_t)get_max_heap_usage();

    for (uint32_t r = 0; r < (uint32_t)SCLOUD_BENCH_ROUNDS; r++) {
        uint64_t t0, t1;

        reset_max_heap_usage();
        t0 = __get_rv_cycle();
        if (crypto_kem_keypair(level, pk, sk) != 0) {
            rc = -3;
            goto cleanup;
        }
        t1 = __get_rv_cycle();
        kg_tot += (t1 - t0);
        if ((uint32_t)get_max_heap_usage() > h_kg) h_kg = (uint32_t)get_max_heap_usage();

        reset_max_heap_usage();
        t0 = __get_rv_cycle();
        if (crypto_kem_enc(level, ct, ss1, pk) != 0) {
            rc = -4;
            goto cleanup;
        }
        t1 = __get_rv_cycle();
        enc_tot += (t1 - t0);
        if ((uint32_t)get_max_heap_usage() > h_enc) h_enc = (uint32_t)get_max_heap_usage();

        reset_max_heap_usage();
        t0 = __get_rv_cycle();
        if (crypto_kem_dec(level, ss2, ct, sk) != 0) {
            rc = -5;
            goto cleanup;
        }
        t1 = __get_rv_cycle();
        dec_tot += (t1 - t0);
        if ((uint32_t)get_max_heap_usage() > h_dec) h_dec = (uint32_t)get_max_heap_usage();

        if (memcmp(ss1, ss2, params->bytes) != 0) {
            rc = -6;
            goto cleanup;
        }
    }

    /* Single-bit tamper implicit reject check */
    ct[params->ciphertextbytes / 2u] ^= 0x01u;
    if (crypto_kem_dec(level, ss3, ct, sk) != 0 ||
        memcmp(ss1, ss3, params->bytes) == 0) {
        rc = -7;
        goto cleanup;
    }

    res->rounds = (uint32_t)SCLOUD_BENCH_ROUNDS;
    res->kg_cycles = kg_tot / (uint32_t)SCLOUD_BENCH_ROUNDS;
    res->enc_cycles = enc_tot / (uint32_t)SCLOUD_BENCH_ROUNDS;
    res->dec_cycles = dec_tot / (uint32_t)SCLOUD_BENCH_ROUNDS;
    res->heap_kg = h_kg;
    res->heap_enc = h_enc;
    res->heap_dec = h_dec;
    res->status = 0;
    rc = 0;

cleanup:
    if (rc != 0) {
        res->status = rc;
    }
    free(pk);
    free(sk);
    free(ct);
    return rc;
}

int main(void)
{
    int status = 0;
    const scloudplus_level_t levels[3] = {SCLOUDPLUS_128, SCLOUDPLUS_192, SCLOUDPLUS_256};

    for (int i = 0; i < 3; i++) {
        if (run_level(levels[i], &g_scloud_results[i]) != 0) {
            status = g_scloud_results[i].status;
            break;
        }
    }
    scloud_bench_done();
    return status;
}

#endif

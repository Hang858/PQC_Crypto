/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense, IIE, CAS.
 */
#include <stdint.h>

#include "SIG_AlgorithmInstance.h"
#include "params.h"
#include "smartchip_sdk_soc.h"
#ifdef BIT_DIRECT_HW_NTT
#include "bit_hw_ntt.h"
#endif

#ifdef BIT_BENCH_TRACE
#include "bit_bench_trace.h"
#endif

#ifndef PERFTIMES
#define PERFTIMES 1000
#endif

_Static_assert(PERFTIMES > 0, "benchmark requires at least one iteration");

/* Inspect with GDB after bit_bench_done. Values are mcycle counts. */
volatile struct {
    uint32_t iterations;
    int status;
    uint64_t keygen_total;
    uint64_t sign_total;
    uint64_t verify_total;
} bit_bench_results;

__attribute__((noinline)) void bit_bench_done(void)
{
    __asm__ volatile("" ::: "memory");
}

#ifdef BIT_BENCH_TRACE
enum { TRACE_BLOCK_SIZE = 10 };
/* Read only after bit_bench_done, so observations do not pause the running board. */
volatile struct {
    uint32_t rounds;
    uint32_t keygen_attempts;
    uint32_t sign_attempts;
    uint32_t mask_attempts;
    uint64_t keygen_cycles;
    uint64_t sign_cycles;
    uint64_t verify_cycles;
} bit_bench_trace[(PERFTIMES + TRACE_BLOCK_SIZE - 1) / TRACE_BLOCK_SIZE];

uint32_t bit_bench_keygen_attempts;
uint32_t bit_bench_sign_attempts;
uint32_t bit_bench_mask_attempts;
#endif

int main(void)
{
    static uint8_t pk[BIT_PUBLICKEYBYTES], sk[BIT_SECRETKEYBYTES], sig[BIT_SIGNBYTES];
    static uint8_t msg[64];
    unsigned long long pk_len, sk_len, sig_len;
    uint64_t keygen_total = 0, sign_total = 0, verify_total = 0;
    int status = 0;
    uint32_t iteration = 0;
#ifdef BIT_DIRECT_HW_NTT
    int ntt_status = bit_hw_ntt_init();
    if (ntt_status != 0)
        status = -10 + ntt_status;
#endif
    for (; status == 0 && iteration < PERFTIMES; ++iteration) {
        msg[0] = (uint8_t)iteration;
        msg[1] = (uint8_t)(iteration >> 8);
        uint64_t start = __get_rv_cycle();
        int rc = sig_keygen(pk, &pk_len, sk, &sk_len);
        uint64_t keygen_cycles = __get_rv_cycle() - start;
        keygen_total += keygen_cycles;
        if (rc != 0 || pk_len != sizeof(pk) || sk_len != sizeof(sk)) {
            status = -2;
            break;
        }

        start = __get_rv_cycle();
        rc = sig_sign(sk, sk_len, msg, sizeof(msg), sig, &sig_len);
        uint64_t sign_cycles = __get_rv_cycle() - start;
        sign_total += sign_cycles;
        if (rc != 0 || sig_len != sizeof(sig)) {
            status = -4;
            break;
        }

        start = __get_rv_cycle();
        rc = sig_verify(pk, pk_len, sig, sig_len, msg, sizeof(msg));
        uint64_t verify_cycles = __get_rv_cycle() - start;
        verify_total += verify_cycles;
        if (rc != 0) {
            status = -6;
            break;
        }
#ifdef BIT_BENCH_TRACE
        unsigned block = iteration / TRACE_BLOCK_SIZE;
        ++bit_bench_trace[block].rounds;
        bit_bench_trace[block].keygen_cycles += keygen_cycles;
        bit_bench_trace[block].sign_cycles += sign_cycles;
        bit_bench_trace[block].verify_cycles += verify_cycles;
        bit_bench_trace[block].keygen_attempts += bit_bench_keygen_attempts;
        bit_bench_trace[block].sign_attempts += bit_bench_sign_attempts;
        bit_bench_trace[block].mask_attempts += bit_bench_mask_attempts;
        bit_bench_keygen_attempts = bit_bench_sign_attempts = bit_bench_mask_attempts = 0;
#endif
    }
    bit_bench_results.iterations = iteration;
    bit_bench_results.status = status;
    bit_bench_results.keygen_total = keygen_total;
    bit_bench_results.sign_total = sign_total;
    bit_bench_results.verify_total = verify_total;
    bit_bench_done();
    return status;
}

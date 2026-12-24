#include "mldsa.h"
#include "smartchip_sdk_soc.h"
#include "ntt_ll_drv.h"

extern int32_t rej_time;

static int dma_failed(void)
{
    return ntt_dma_timeouts != 0U || ntt_dma_bus_errors != 0U;
}

volatile struct {
    uint32_t rounds;
    uint32_t sign_attempts;
    uint64_t keygen_cycles;
    uint64_t sign_cycles;
    uint64_t verify_cycles;
} dsa_bench_trace[100];

volatile struct {
    uint32_t iterations;
    int status;
    uint64_t keygen_total;
    uint64_t sign_total;
    uint64_t verify_total;
} dsa_bench_results;

__attribute__((noinline)) void dsa_bench_done(void)
{
    __asm__ volatile("" ::: "memory");
}

int main(void)
{
    static uint8_t pk[MLDSA_44_PUBLICKEYBYTES_MAX];
    static uint8_t sk[MLDSA_44_SECRETKEYBYTES_MAX];
    static uint8_t sig[MLDSA_44_SIGNATUREBYTES_MAX];
    static uint8_t msg[64];
    size_t siglen;
    uint64_t keygen = 0, sign = 0, verify = 0;
    unsigned i = 0;
    int stage = -1;

    if (MLDSA_init() == 0 && !dma_failed()) {
        for (; i < 1000; ++i) {
            msg[0] = (uint8_t)i;
            msg[1] = (uint8_t)(i >> 8);
            uint64_t start = __get_rv_cycle();
            int rc = MLDSA_crypto_sign_keypair(MLDSA_44, pk, sk);
            uint64_t keygen_cycles = __get_rv_cycle() - start;
            keygen += keygen_cycles;
            if (rc != 0 || dma_failed()) { stage = -2; break; }

            start = __get_rv_cycle();
            rc = MLDSA_crypto_sign_signature(MLDSA_44, sig, &siglen, msg, sizeof(msg), sk);
            uint64_t sign_cycles = __get_rv_cycle() - start;
            sign += sign_cycles;
            if (rc != 0 || dma_failed() || siglen != sizeof(sig)) { stage = -3; break; }

            start = __get_rv_cycle();
            rc = MLDSA_crypto_sign_verify(MLDSA_44, sig, siglen, msg, sizeof(msg), pk);
            uint64_t verify_cycles = __get_rv_cycle() - start;
            verify += verify_cycles;
            if (rc != 0 || dma_failed()) { stage = -4; break; }

            unsigned block = i / 10;
            ++dsa_bench_trace[block].rounds;
            dsa_bench_trace[block].sign_attempts += (uint32_t)rej_time;
            dsa_bench_trace[block].keygen_cycles += keygen_cycles;
            dsa_bench_trace[block].sign_cycles += sign_cycles;
            dsa_bench_trace[block].verify_cycles += verify_cycles;
        }
    }
    dsa_bench_results.iterations = i;
    dsa_bench_results.status = i == 1000 ? 0 : stage;
    dsa_bench_results.keygen_total = keygen;
    dsa_bench_results.sign_total = sign;
    dsa_bench_results.verify_total = verify;
    dsa_bench_done();
    return dsa_bench_results.status;
}

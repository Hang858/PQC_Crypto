/* Test firmware only. The seeded NGCC generator is not a board entropy source. */
#include <stdint.h>
#include <string.h>
#include "params.h"
#include "KEM_AlgorithmInstance.h"
#include "drng.h"
#include "vector.h"
#ifdef LAC_HW_NTT
#include "ntt_ll_drv.h"
#endif
extern DRNG_ctx drng_algorithm;
volatile int lac_status = -1;
volatile unsigned lac_completed;
volatile uint64_t lac_keygen_cycles, lac_enc_cycles, lac_dec_cycles;
static uint8_t pk[PKE_PUBLIC_KEY_BYTES], sk[KEM_SK_BYTES], ct[PKE_CIPHERTEXT_BYTES];
_Static_assert(sizeof pk == sizeof expected_PK && sizeof sk == sizeof expected_SK &&
               sizeof ct == sizeof expected_CT && KEM_SS_BYTES == sizeof expected_SS, "wrong vector");
_Static_assert(NTESTS > 0, "at least one test required");

static inline uint32_t cycles(void)
{
#ifdef __riscv
    uint32_t t;
    __asm__ volatile("rdcycle %0" : "=r"(t) :: "memory");
    return t;
#else
    return 0;
#endif
}

static int run_tests(void)
{
    uint8_t ss[KEM_SS_BYTES], dec[KEM_SS_BYTES];
    unsigned long long p, s, c, a, b;
    if (init_random_number(&drng_algorithm, expected_Seed, sizeof expected_Seed)) return 1;
    for (unsigned i = 0; i < NTESTS; ++i) {
        uint32_t t = cycles();
        int rc = kem_keygen(pk, &p, sk, &s);
        lac_keygen_cycles += (uint32_t)(cycles() - t);
        if (rc || p != sizeof pk || s != sizeof sk) return 2;
        if (!i && (memcmp(pk, expected_PK, p) || memcmp(sk, expected_SK, s))) return 3;
        t = cycles();
        rc = kem_enc(pk, p, ss, &a, ct, &c);
        lac_enc_cycles += (uint32_t)(cycles() - t);
        if (rc || a != sizeof ss || c != sizeof ct) return 4;
        if (!i && (memcmp(ct, expected_CT, c) || memcmp(ss, expected_SS, a))) return 5;
        t = cycles();
        rc = kem_dec(sk, s, ct, c, dec, &b);
        lac_dec_cycles += (uint32_t)(cycles() - t);
        if (rc || b != a || memcmp(ss, dec, a)) return 6;
        if (!i) {
            ct[0] ^= 1;
            if (kem_dec(sk, s, ct, c, dec, &b) || b != a || !memcmp(ss, dec, a)) return 7;
        }
        ++lac_completed;
    }
    return 0;
}

__attribute__((noinline)) void lac_done(void) { __asm__ volatile("" ::: "memory"); }
int main(void)
{
    lac_status = run_tests();
#ifdef LAC_HW_NTT
    ntt_clear_ram1(6 * 512);
#endif
    lac_done();
    return lac_status;
}

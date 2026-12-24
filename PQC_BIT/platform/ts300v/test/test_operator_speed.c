/* TS300V BiT operator benchmark (unified OP_* v2). Inspect op_bench_results in GDB. */
#include <stdint.h>

#include "operator_interface.h"
#include "smartchip_sdk_soc.h"

#ifndef PERFTIMES
#define PERFTIMES 1000
#endif

enum { N = 256, Q = 7681, WARMUP = 8 };
_Static_assert(PERFTIMES > 0, "PERFTIMES must be positive");

static const uint32_t BIT_BENCH_OMEGA[192] = {
    364975553U, 255856448U, 265818072U, 208538734U, 359601519U, 342430825U,  72090700U, 242224752U,
     92669318U, 391911260U, 188484412U, 351409394U, 339874882U,  54657858U, 355931447U,   7929977U,
    462953368U, 125896577U, 185469710U, 220466468U, 418453745U,  97191371U,  99943925U, 335811588U,
    242880122U, 131467222U, 398596034U, 372774456U, 356783428U, 373233215U, 184552192U, 136841256U,
    319623949U,   6750311U, 133892091U, 409606250U, 416815320U,  91686263U, 469703679U, 309662325U,
    467409884U, 100599295U, 206638161U, 351999227U, 337253402U, 247205564U, 343479417U, 167447035U,
    477437045U, 295375259U, 380114600U, 270405662U,  28705206U, 458890074U, 388044577U, 417863912U,
     53084970U, 379721378U,    458759U,  41812606U, 261623704U, 113903306U, 235933200U, 289345855U,
    174656105U, 385488634U, 452074226U,  69207072U, 363599276U, 275320937U, 216927470U, 426842481U,
    169019923U, 447093414U, 173607513U, 361829777U, 125765503U, 100402684U, 471538715U, 476912749U,
     47645399U,  99681777U, 100468221U,  95946168U, 412555415U, 278728861U, 323621706U, 443030120U,
    245763750U, 322376503U, 412293267U, 398661571U, 185797395U, 322245429U, 253300505U, 146344121U,
    334828533U,  98108889U, 206113865U,  88474950U, 110167697U, 188943171U, 145754288U, 268242941U,
     24445301U, 142542975U, 241962604U,  47842010U, 346690730U, 460135277U, 388306725U, 297931202U,
    223939929U, 490675519U, 182782693U, 191302503U, 324342613U, 364910016U, 156305745U, 223153485U,
    434313699U, 392107871U, 426973555U, 226495872U,    131074U, 443423342U, 252317450U, 344396935U,
     38799317U, 184290995U,  33364102U, 284298105U, 240979801U, 263722085U, 458037116U, 287970698U,
     99556677U, 347019908U, 355141654U,  50927464U, 139598349U, 411372346U, 165943392U, 284826053U,
    415697193U, 338564354U, 280035411U, 449255435U,  42075949U, 451546005U, 136515857U,  19209359U,
     38605177U, 309198972U, 147984069U, 451219878U, 218501491U, 282791776U, 475274351U, 243992459U,
    153357131U, 225054755U, 196481295U, 178195845U, 418515711U, 226102970U, 147261981U,  70261129U,
     29559522U,  14550704U, 386797606U,  75432370U, 191240220U, 153294978U, 261361681U, 234690511U,
    367658081U, 487922765U,  96738159U, 459473611U, 254738583U,  77404494U, 488575019U, 181340490U,
    258022896U, 344659504U,  88344758U, 419633760U, 135793769U, 141624945U, 368450003U, 491657511U
};

static _Alignas(4) int16_t poly_a[N], poly_b[N], poly_out[N];
static _Alignas(8) uint8_t hash_input[512], hash_output[4096];

typedef struct {
    uint64_t total_cycles;
    uint64_t min_cycles;
    uint32_t calls;
    uint32_t checksum;
    int status;
} op_measurement;

volatile struct {
    int status;
    op_measurement shake128_36_to_504;
    op_measurement shake256_68_to_4068;
    op_measurement sha3_256_512_to_32;
    op_measurement ntt;
    op_measurement intt;
    op_measurement pointwise;
} op_bench_results;

__attribute__((noinline)) void op_bench_done(void)
{
    __asm__ volatile("" ::: "memory");
}

static int hash_call(uint8_t alg, int inlen, int outlen)
{
    uint64_t state[OP_STATE_SIZE_SHA3 / sizeof(uint64_t)];
    if (OP_hash_init(alg, state, sizeof(state)) != OP_SUCCESS ||
        OP_hash_absorb(alg, state, sizeof(state), hash_input, inlen) != OP_SUCCESS ||
        OP_hash_squeeze(alg, state, sizeof(state), hash_output, outlen) != OP_SUCCESS)
        return -1;
    return 0;
}

static int forward(void)
{
    if (OP_ntt_load(0U, poly_a) != OP_SUCCESS ||
        OP_ntt_op(OP_NTT_FWD, 0U, 0U, 2U, 0) != OP_SUCCESS ||
        OP_ntt_store(poly_out, 2U) != OP_SUCCESS)
        return -1;
    return 0;
}

static int inverse(void)
{
    if (OP_ntt_load(0U, poly_a) != OP_SUCCESS ||
        OP_ntt_op(OP_NTT_INV, 0U, 0U, 2U, 0) != OP_SUCCESS ||
        OP_ntt_store(poly_out, 2U) != OP_SUCCESS)
        return -1;
    return 0;
}

static int pointwise(void)
{
    if (OP_ntt_load(0U, poly_a) != OP_SUCCESS ||
        OP_ntt_load(1U, poly_b) != OP_SUCCESS ||
        OP_ntt_op(OP_NTT_PWM8, 0U, 1U, 2U, 0) != OP_SUCCESS ||
        OP_ntt_store(poly_out, 2U) != OP_SUCCESS)
        return -1;
    return 0;
}

static int shake128_case(void) { return hash_call(OP_ALG_SHAKE128, 36, 504); }
static int shake256_case(void) { return hash_call(OP_ALG_SHAKE256, 68, 4068); }
static int sha3_case(void) { return hash_call(OP_ALG_SHA3_256, 512, 32); }

static uint32_t hash_checksum(unsigned len)
{
    uint32_t sum = UINT32_C(2166136261);
    for (unsigned i = 0; i < len; ++i)
        sum = (sum ^ hash_output[i]) * UINT32_C(16777619);
    return sum;
}

static uint32_t poly_checksum(void)
{
    uint32_t sum = UINT32_C(2166136261);
    for (unsigned i = 0; i < N; ++i)
        sum = (sum ^ (uint32_t)(uint16_t)poly_out[i]) * UINT32_C(16777619);
    return sum;
}

static int measure(volatile op_measurement *result, int (*call)(void), unsigned hash_len)
{
    op_measurement measured = { .min_cycles = UINT64_MAX };

    for (unsigned i = 0; i < WARMUP && measured.status == 0; ++i)
        measured.status = call();

    for (unsigned i = 0; i < PERFTIMES && measured.status == 0; ++i) {
        uint64_t start = __get_rv_cycle();
        int status = call();
        uint64_t elapsed = __get_rv_cycle() - start;
        measured.status = status;
        if (status == 0) {
            measured.total_cycles += elapsed;
            if (elapsed < measured.min_cycles)
                measured.min_cycles = elapsed;
            ++measured.calls;
        }
    }
    if (measured.calls != 0)
        measured.checksum = hash_len != 0 ? hash_checksum(hash_len) : poly_checksum();
    else
        measured.min_cycles = 0;
    *result = measured;
    return measured.status;
}

int main(void)
{
    static const op_ntt_cfg_t cfg = {
        BIT_BENCH_OMEGA,
        (uint32_t)(sizeof(BIT_BENCH_OMEGA) / sizeof(BIT_BENCH_OMEGA[0])),
        Q,
        N,
        8U,
        16U,
        8U
    };

    for (unsigned i = 0; i < sizeof(hash_input); ++i)
        hash_input[i] = (uint8_t)(17 * i + 3);
    for (unsigned i = 0; i < N; ++i) {
        poly_a[i] = (int16_t)((101 * i + 17) % Q);
        poly_b[i] = (int16_t)((43 * i * i + 7) % Q);
    }

    if (OP_ntt_init(&cfg) != OP_SUCCESS)
        op_bench_results.status = -1;
    else if (measure(&op_bench_results.shake128_36_to_504, shake128_case, 504) != 0)
        op_bench_results.status = -2;
    else if (measure(&op_bench_results.shake256_68_to_4068, shake256_case, 4068) != 0)
        op_bench_results.status = -3;
    else if (measure(&op_bench_results.sha3_256_512_to_32, sha3_case, 32) != 0)
        op_bench_results.status = -4;
    else if (measure(&op_bench_results.ntt, forward, 0) != 0)
        op_bench_results.status = -5;
    else if (measure(&op_bench_results.intt, inverse, 0) != 0)
        op_bench_results.status = -6;
    else if (measure(&op_bench_results.pointwise, pointwise, 0) != 0)
        op_bench_results.status = -7;

    op_bench_done();
    return op_bench_results.status;
}

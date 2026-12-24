#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include "mldsa.h"
#include "operator_interface.h"
#include "params.h"
#include "config.h"

#define MLEN 59
#define CTXLEN 14
#define PERFTESTS 1000

/**
 * @brief 单次计时工具函数，计算时间差，返回纳秒
 */
static inline uint64_t ts_diff_ns(const struct timespec *start, const struct timespec *end)
{
    uint64_t sec = (uint64_t)(end->tv_sec - start->tv_sec);
    uint64_t nsec = (uint64_t)(end->tv_nsec - start->tv_nsec);
    return sec * 1000000000ULL + nsec;
}

// #define SEC_LEVEL       MLDSA_44
// #define SEC_LEVEL       MLDSA_65
// #define SEC_LEVEL       MLDSA_87
extern mldsa_level_t g_curr_level;
uint64_t  total_rej = 0;
int dilithium_perftest(void)
{
  for (mldsa_level_t level = MLDSA_44; level <= MLDSA_87; ++level) {
    g_curr_level = level;
    size_t i, j;
    int ret;
    size_t mlen, smlen;
    uint8_t b;
    uint8_t ctx[CTXLEN] = {0};
    uint8_t *m, *m2, * sm, * pk, * sk;
    
    m = (uint8_t*)calloc(MLEN + CRYPTO_BYTES, sizeof(uint8_t));
    m2 = calloc(MLEN + CRYPTO_BYTES, sizeof(uint8_t));
    sm = calloc(MLEN + CRYPTO_BYTES, sizeof(uint8_t));
    pk = calloc(CRYPTO_PUBLICKEYBYTES, sizeof(uint8_t));
    sk = calloc(CRYPTO_SECRETKEYBYTES, sizeof(uint8_t));

  
    snprintf((char*)ctx,CTXLEN,"test_dilitium");
    // 初始化统一槽位式 NTT 算子（OP_ntt_init）
    MLDSA_init();

// ---------------- 性能统计变量 ----------------
    extern int32_t rej_time;  
    const size_t warmup = 10; // 预热次数，填充cache
    uint64_t keypair_total = 0, keypair_min = UINT64_MAX, keypair_max = 0;
    uint64_t sign_total    = 0, sign_min    = UINT64_MAX, sign_max    = 0;
    uint64_t open_total    = 0, open_min    = UINT64_MAX, open_max    = 0;
    uint64_t  rej_total    = 0, rej_min     = UINT64_MAX, rej_max     = 0;
    struct timespec t_start, t_end;

    for(i = 0; i < PERFTESTS; ++i) {
      OP_trng(m, MLEN);

      // ========== 1. Keypair 密钥生成计时 ==========
      clock_gettime(CLOCK_MONOTONIC, &t_start);
      ret = MLDSA_crypto_sign_keypair(level, pk, sk);
      clock_gettime(CLOCK_MONOTONIC, &t_end);
      if(ret != 0) {
          fprintf(stderr, "keypair failed\n");
          return -1;
      }
      uint64_t dur_kp = ts_diff_ns(&t_start, &t_end);
      if(i >= warmup) { // 预热阶段不计入统计
          keypair_total += dur_kp;
          if(dur_kp < keypair_min) keypair_min = dur_kp;
          if(dur_kp > keypair_max) keypair_max = dur_kp;
      }

      // ========== 2. Sign 签名计时 ==========
      clock_gettime(CLOCK_MONOTONIC, &t_start);
      ret = MLDSA_crypto_sign_ctx(level, sm, &smlen, m, MLEN, ctx, CTXLEN, sk);
      clock_gettime(CLOCK_MONOTONIC, &t_end);
      if(ret != 0) {
          fprintf(stderr, "sign failed\n");
          return -1;
      }
      uint64_t dur_sign = ts_diff_ns(&t_start, &t_end);
      if(i >= warmup) {
          sign_total += dur_sign;
          if(dur_sign < sign_min) sign_min = dur_sign;
          if(dur_sign > sign_max) sign_max = dur_sign;
      }

      // ==========3. Verify(open) 验签计时 ==========
      clock_gettime(CLOCK_MONOTONIC, &t_start);
      ret = MLDSA_crypto_sign_open_ctx(level, m2, &mlen, sm, smlen, ctx, CTXLEN, pk);
      clock_gettime(CLOCK_MONOTONIC, &t_end);
      if(ret) {
        fprintf(stderr, "Verification failed\n");
        return -1;
      }
      uint64_t dur_open = ts_diff_ns(&t_start, &t_end);
      if(i >= warmup) {
          open_total += dur_open;
          if(dur_open < open_min) open_min = dur_open;
          if(dur_open > open_max) open_max = dur_open;
      }

      #if ENABLE_PERFORM_TEST
      if(i >= warmup) {
        rej_total += rej_time;
        if(rej_time < rej_min) rej_min = rej_time;
        if(rej_time > rej_max) rej_max = rej_time;
      }
      #endif

      if(smlen != MLEN + CRYPTO_BYTES) {
        fprintf(stderr, "Signed message lengths wrong\n");
        return -1;
      }
      if(mlen != MLEN) {
        fprintf(stderr, "Message lengths wrong\n");
        return -1;
      }
      for(j = 0; j < MLEN; ++j) {
        if(m2[j] != m[j]) {
          fprintf(stderr, "Messages don't match\n");
          return -1;
        }
      }

   
    }

    // ========== 输出性能结果（跳过warmup样本） ==========
    size_t sample_cnt = PERFTESTS - warmup;
    printf("==== ML-DSA LEVEL(%d) Performance (sample count:%zu) ====\n", level,sample_cnt);
    printf("Keypair:  avg=%llu ns, min=%llu ns, max=%llu ns\n",
            keypair_total / sample_cnt, keypair_min, keypair_max);
    printf("Sign:     avg=%llu ns, min=%llu ns, max=%llu ns\n",
            sign_total / sample_cnt, sign_min, sign_max);
    printf("Verify:   avg=%llu ns, min=%llu ns, max=%llu ns\n",
            open_total / sample_cnt, open_min, open_max);
    printf("rej:      avg=%llu ,   min=%llu ,   max=%llu \n",
            rej_total / sample_cnt, rej_min, rej_max);

    printf("CRYPTO_PUBLICKEYBYTES = %d\n", CRYPTO_PUBLICKEYBYTES);
    printf("CRYPTO_SECRETKEYBYTES = %d\n", CRYPTO_SECRETKEYBYTES);
    printf("CRYPTO_BYTES = %d\n", CRYPTO_BYTES);

    free(m);  m = NULL;
    free(m2); m2 = NULL;
    free(sm); sm = NULL;
    free(pk); pk = NULL;
    free(sk); sk = NULL;
  }

  return 0;
}

#include "malloc.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "mem/malloc.h"
#include "operator_interface.h"
#include "params.h"
#include <time.h>

#define NTESTS 1

#define SEC_LEVEL       MLKEM_512
// #define SEC_LEVEL       MLKEM_768
// #define SEC_LEVEL       MLKEM_1024

extern mlkem_level_t g_curr_level;



#define PERFTESTS 1000

/**
 * @brief 单次计时工具函数，计算时间差，返回纳秒
 */
uint64_t ts_diff_ns(const struct timespec *start, const struct timespec *end)
{
    uint64_t sec = (uint64_t)(end->tv_sec - start->tv_sec);
    uint64_t nsec = (uint64_t)(end->tv_nsec - start->tv_nsec);
    return sec * 1000000000ULL + nsec;
}


static int testperf(mlkem_level_t level)
{

  uint8_t *pk = malloc(KYBER_PUBLICKEYBYTES);
  uint8_t *sk = malloc(KYBER_SECRETKEYBYTES);
  uint8_t *ct = malloc(KYBER_CIPHERTEXTBYTES);
  uint8_t key_a[KYBER_SSBYTES];
  uint8_t key_b[KYBER_SSBYTES];

// ---------------- 性能统计变量 ----------------
  extern int32_t rej_time;  
  const size_t warmup = 10; // 预热次数，填充cache
  uint64_t keypair_total = 0, keypair_min = UINT64_MAX, keypair_max = 0;
  uint64_t sign_total    = 0, sign_min    = UINT64_MAX, sign_max    = 0;
  uint64_t open_total    = 0, open_min    = UINT64_MAX, open_max    = 0;
  // uint64_t  rej_total    = 0, rej_min     = UINT64_MAX, rej_max     = 0;
  struct timespec t_start, t_end;

  for(int i = 0; i < PERFTESTS; ++i) {

    clock_gettime(CLOCK_MONOTONIC, &t_start);
    //Alice generates a public key
    MLKEM_crypto_kem_keypair(level, pk, sk);
    clock_gettime(CLOCK_MONOTONIC, &t_end);
    uint64_t dur_kp = ts_diff_ns(&t_start, &t_end);
    if(i >= warmup) { // 预热阶段不计入统计
        keypair_total += dur_kp;
        if(dur_kp < keypair_min) keypair_min = dur_kp;
        if(dur_kp > keypair_max) keypair_max = dur_kp;
    }

    clock_gettime(CLOCK_MONOTONIC, &t_start);
    //Bob derives a secret key and creates a response
    MLKEM_crypto_kem_enc(level, ct, key_b, pk);
    clock_gettime(CLOCK_MONOTONIC, &t_end);

    uint64_t dur_sign = ts_diff_ns(&t_start, &t_end);
    if(i >= warmup) {
        sign_total += dur_sign;
        if(dur_sign < sign_min) sign_min = dur_sign;
        if(dur_sign > sign_max) sign_max = dur_sign;
    }
    
    clock_gettime(CLOCK_MONOTONIC, &t_start);
    //Alice uses Bobs response to get her shared key
    MLKEM_crypto_kem_dec(level, key_a, ct, sk);
    clock_gettime(CLOCK_MONOTONIC, &t_end);
    uint64_t dur_open = ts_diff_ns(&t_start, &t_end);
    if(i >= warmup) {
        open_total += dur_open;
        if(dur_open < open_min) open_min = dur_open;
        if(dur_open > open_max) open_max = dur_open;
    }

    if(memcmp(key_a, key_b, KYBER_SSBYTES)) {
      printf("ERROR keys\n");
      return 1;
    }

  } 
  free(pk); pk = NULL;
  free(sk); sk = NULL;
  free(ct); ct = NULL;

  // ========== 输出性能结果（跳过warmup样本） ==========
    size_t sample_cnt = PERFTESTS - warmup;
    printf("==== kyber LEVEL(%d) Performance (sample count:%zu) ====\n", level,sample_cnt);
    printf("Keypair:  avg=%llu ns, min=%llu ns, max=%llu ns\n",
            keypair_total / sample_cnt, keypair_min, keypair_max);
    printf("kem_enc:     avg=%llu ns, min=%llu ns, max=%llu ns\n",
            sign_total / sample_cnt, sign_min, sign_max);
    printf("kem_dec:   avg=%llu ns, min=%llu ns, max=%llu ns\n",
            open_total / sample_cnt, open_min, open_max);

  return 0;
}


static int test_keys(void)
{
  // reset_max_heap_usage();

  uint8_t *pk = malloc(KYBER_PUBLICKEYBYTES);
  uint8_t *sk = malloc(KYBER_SECRETKEYBYTES);
  uint8_t *ct = malloc(KYBER_CIPHERTEXTBYTES);
  uint8_t key_a[KYBER_SSBYTES];
  uint8_t key_b[KYBER_SSBYTES];

  // size_t max_heap_usage = get_max_heap_usage();
  // printf("Max heap usage during test_keys: %zu bytes\n", max_heap_usage);
  
  //Alice generates a public key
  // reset_max_heap_usage();
  MLKEM_crypto_kem_keypair(SEC_LEVEL, pk, sk);
  // max_heap_usage = get_max_heap_usage();
  // printf("Max heap usage during MLKEM_crypto_kem_keypair: %zu bytes\n", max_heap_usage);
  // printf("pk: ");
  // for(int i = 0; i < CRYPTO_PUBLICKEYBYTES; i++) {
  //   printf("%02x", pk[i]);
  // }
  // printf("\n");
  // printf("sk: ");
  // for(int i = 0; i < CRYPTO_SECRETKEYBYTES; i++) {
  //   printf("%02x", sk[i]);
  // }
  // printf("\n");

  //Bob derives a secret key and creates a response
  // reset_max_heap_usage();
  MLKEM_crypto_kem_enc(SEC_LEVEL, ct, key_b, pk);
  // max_heap_usage = get_max_heap_usage();
  // printf("Max heap usage during MLKEM_crypto_kem_enc: %zu bytes\n", max_heap_usage);
  // printf("ct: ");
  // for(int i = 0; i < CRYPTO_CIPHERTEXTBYTES; i++) {
  //   printf("%02x", ct[i]);
  // }
  // printf("\n");
  // printf("key_b: ");
  // for(int i = 0; i < CRYPTO_BYTES; i++) {
  //   printf("%02x", key_b[i]);
  // }
  // printf("\n");
  // printf("pk: ");
  // for(int i = 0; i < CRYPTO_PUBLICKEYBYTES; i++) {
  //   printf("%02x", pk[i]);
  // }
  // printf("\n");

  //Alice uses Bobs response to get her shared key
  // reset_max_heap_usage();
  MLKEM_crypto_kem_dec(SEC_LEVEL, key_a, ct, sk);
  // max_heap_usage = get_max_heap_usage();
  // printf("Max heap usage during MLKEM_crypto_kem_dec: %zu bytes\n", max_heap_usage);
  // printf("key_a: ");
  // for(int i = 0; i < CRYPTO_BYTES; i++) {
  //   printf("%02x", key_a[i]);
  // }
  // printf("\n");
  // printf("sk: ");
  // for(int i = 0; i < CRYPTO_SECRETKEYBYTES; i++) {
  //   printf("%02x", sk[i]);
  // }
  // printf("\n");
  // printf("ct: ");
  // for(int i = 0; i < CRYPTO_CIPHERTEXTBYTES; i++) {
  //   printf("%02x", ct[i]);
  // }
  // printf("\n");

  if(memcmp(key_a, key_b, KYBER_SSBYTES)) {
    printf("ERROR keys\n");
    return 1;
  }

  free(pk); pk = NULL;
  free(sk); sk = NULL;
  free(ct); ct = NULL;

  return 0;
}

static int test_invalid_sk_a(void)
{
  // reset_max_heap_usage();
  uint8_t *pk = malloc(KYBER_PUBLICKEYBYTES);
  uint8_t *sk = malloc(KYBER_SECRETKEYBYTES);
  uint8_t *ct = malloc(KYBER_CIPHERTEXTBYTES);
  uint8_t key_a[KYBER_SSBYTES];
  uint8_t key_b[KYBER_SSBYTES];


  //Alice generates a public key
  MLKEM_crypto_kem_keypair(SEC_LEVEL, pk, sk);

  //Bob derives a secret key and creates a response
  MLKEM_crypto_kem_enc(SEC_LEVEL, ct, key_b, pk);

  //Replace secret key with random values
  OP_trng(sk, KYBER_SECRETKEYBYTES);

  //Alice uses Bobs response to get her shared key
  MLKEM_crypto_kem_dec(SEC_LEVEL, key_a, ct, sk);

  if(!memcmp(key_a, key_b, KYBER_SSBYTES)) {
    printf("ERROR invalid sk\n");
    return 1;
  }

  free(pk); pk = NULL;
  free(sk); sk = NULL;
  free(ct); ct = NULL;

  return 0;
}

static int test_invalid_ciphertext(void)
{
  uint8_t *pk = malloc(KYBER_PUBLICKEYBYTES);
  uint8_t *sk = malloc(KYBER_SECRETKEYBYTES);
  uint8_t *ct = malloc(KYBER_CIPHERTEXTBYTES);
  uint8_t key_a[KYBER_SSBYTES];
  uint8_t key_b[KYBER_SSBYTES];
  uint8_t b;
  size_t pos;

  do {
    OP_trng(&b, sizeof(uint8_t));
  } while(!b);
  OP_trng((uint8_t *)&pos, sizeof(size_t));

  //Alice generates a public key
  MLKEM_crypto_kem_keypair(SEC_LEVEL, pk, sk);

  //Bob derives a secret key and creates a response
  MLKEM_crypto_kem_enc(SEC_LEVEL, ct, key_b, pk);

  //Change some byte in the ciphertext (i.e., encapsulated key)
  ct[pos % KYBER_CIPHERTEXTBYTES] ^= b;

  //Alice uses Bobs response to get her shared key
  MLKEM_crypto_kem_dec(SEC_LEVEL, key_a, ct, sk);

  if(!memcmp(key_a, key_b, KYBER_SSBYTES)) {
    printf("ERROR invalid ciphertext\n");
    return 1;
  }

  free(pk); pk = NULL;
  free(sk); sk = NULL;
  free(ct); ct = NULL;
  return 0;
}

int main(void)
{
  g_curr_level = SEC_LEVEL;
  unsigned int i;
  int r;

  //printf("KYBER_SECRETKEYBYTES:  %d\n",KYBER_SECRETKEYBYTES);
  //printf("KYBER_PUBLICKEYBYTES:  %d\n",KYBER_PUBLICKEYBYTES);
  //printf("KYBER_CIPHERTEXTBYTES: %d\n",KYBER_CIPHERTEXTBYTES);
  //printf("KYBER_SSBYTES: %d\n",KYBER_SSBYTES);

  MLKEM_init();

  for(i=0;i<NTESTS;i++) {
    r  = test_keys();
    r |= test_invalid_sk_a();
    r |= test_invalid_ciphertext();
    if(r)
      return 1;
  }



  g_curr_level = MLKEM_512;
  printf("KYBER_SECRETKEYBYTES:  %d\n",KYBER_SECRETKEYBYTES);
  printf("KYBER_PUBLICKEYBYTES:  %d\n",KYBER_PUBLICKEYBYTES);
  printf("KYBER_CIPHERTEXTBYTES: %d\n",KYBER_CIPHERTEXTBYTES);
  testperf(MLKEM_512);

  g_curr_level = MLKEM_768;
  printf("KYBER_SECRETKEYBYTES:  %d\n",KYBER_SECRETKEYBYTES);
  printf("KYBER_PUBLICKEYBYTES:  %d\n",KYBER_PUBLICKEYBYTES);
  printf("KYBER_CIPHERTEXTBYTES: %d\n",KYBER_CIPHERTEXTBYTES);
  testperf(MLKEM_768);

  g_curr_level = MLKEM_1024;
  printf("KYBER_SECRETKEYBYTES:  %d\n",KYBER_SECRETKEYBYTES);
  printf("KYBER_PUBLICKEYBYTES:  %d\n",KYBER_PUBLICKEYBYTES);
  printf("KYBER_CIPHERTEXTBYTES: %d\n",KYBER_CIPHERTEXTBYTES);
  testperf(MLKEM_1024);
  return 0;
}

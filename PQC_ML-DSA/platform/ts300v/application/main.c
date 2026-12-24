#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "malloc.h"
#include "mldsa.h"
#include "operator_interface.h"
#include "params.h"

#ifndef USE_UART_MAIN
#define USE_UART_MAIN		1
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

#define MLEN 59
#define CTXLEN 14
#define NTESTS 100
//#define F		(20 * 1000)
#define F		(1)

#define SEC_LEVEL       MLDSA_44
// #define SEC_LEVEL       MLDSA_65
// #define SEC_LEVEL       MLDSA_87
extern mldsa_level_t g_curr_level;

#include "smartchip_sdk_soc.h"
extern int32_t rej_time;
uint64_t start, end, time1 = 0, time2 = 0, time3 = 0, total_rej = 0;
int32_t avg_sign_time = 0;
int32_t max_heap_usage0, max_heap_usage1, max_heap_usage2, max_heap_usage3;
int main(void)
{
    g_curr_level = SEC_LEVEL;
  size_t i, j;
  int ret;
  size_t mlen, smlen;
  uint8_t b;
  uint8_t ctx[CTXLEN] = {0};
  uint8_t *m, *m2, * sm, * pk, * sk;

  reset_max_heap_usage();
  m = (uint8_t*)calloc(MLEN + CRYPTO_BYTES, sizeof(uint8_t));
  m2 = calloc(MLEN + CRYPTO_BYTES, sizeof(uint8_t));
  sm = calloc(MLEN + CRYPTO_BYTES, sizeof(uint8_t));
  pk = calloc(CRYPTO_PUBLICKEYBYTES, sizeof(uint8_t));
  sk = calloc(CRYPTO_SECRETKEYBYTES, sizeof(uint8_t));
  max_heap_usage0 = get_max_heap_usage();

  snprintf((char*)ctx,CTXLEN,"test_dilitium");
  // 初始化统一槽位式 NTT 算子（OP_ntt_init）
  MLDSA_init();

  for(i = 0; i < NTESTS; ++i) {
    OP_trng(m, MLEN);

    reset_max_heap_usage();
    start = __get_rv_cycle();
    MLDSA_crypto_sign_keypair(SEC_LEVEL, pk, sk);
    end = __get_rv_cycle();
    time1 += (end - start) / F; // ms
    max_heap_usage1 = get_max_heap_usage();

    reset_max_heap_usage();
    start = __get_rv_cycle();
    MLDSA_crypto_sign_ctx(SEC_LEVEL, sm, &smlen, m, MLEN, ctx, CTXLEN, sk);
    end = __get_rv_cycle();
    time2 += (end - start) / F; // ms
    max_heap_usage2 = get_max_heap_usage();

    reset_max_heap_usage();
    start = __get_rv_cycle();
    ret = MLDSA_crypto_sign_open_ctx(SEC_LEVEL, m2, &mlen, sm, smlen, ctx, CTXLEN, pk);
    end = __get_rv_cycle();
    time3 += (end - start) / F; // ms
    max_heap_usage3 = get_max_heap_usage();
#if ENABLE_PERFORM_TEST
    total_rej += rej_time;
#endif

    if(ret) {
      fprintf(stderr, "Verification failed\n");
      return -1;
    }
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

//    OP_trng((uint8_t *)&j, sizeof(j));
//    do {
//      OP_trng(&b, 1);
//    } while(!b);
//    sm[j % (MLEN + CRYPTO_BYTES)] += b;
//    ret = MLDSA_crypto_sign_open_ctx(SEC_LEVEL, m2, &mlen, sm, smlen, ctx, CTXLEN, pk);
//    if(!ret) {
//      fprintf(stderr, "Trivial forgeries possible\n");
//      return -1;
//    }
  }

  time1 = time1 / NTESTS;
  time2 = time2 / NTESTS;
  time3 = time3 / NTESTS;
  avg_sign_time = time2 / total_rej;

  printf("CRYPTO_PUBLICKEYBYTES = %d\n", CRYPTO_PUBLICKEYBYTES);
  printf("CRYPTO_SECRETKEYBYTES = %d\n", CRYPTO_SECRETKEYBYTES);
  printf("CRYPTO_BYTES = %d\n", CRYPTO_BYTES);

  free(m);  m = NULL;
  free(m2); m2 = NULL;
  free(sm); sm = NULL;
  free(pk); pk = NULL;
  free(sk); sk = NULL;

  return 0;
}
#endif

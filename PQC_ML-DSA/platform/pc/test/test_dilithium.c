#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "malloc.h"
#include "mldsa.h"
#include "operator_interface.h"
#include "params.h"

#define MLEN 59
#define CTXLEN 14
#define NTESTS 1

// #define SEC_LEVEL       MLDSA_44
// #define SEC_LEVEL       MLDSA_65
// #define SEC_LEVEL       MLDSA_87
extern mldsa_level_t g_curr_level;
int main(void)
{
  for (mldsa_level_t level = MLDSA_44; level <= MLDSA_44; ++level) {
    g_curr_level = level;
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

    size_t max_heap_usage = get_max_heap_usage();
    printf("Max heap usage before tests: %zu bytes\n", max_heap_usage);
  
    snprintf((char*)ctx,CTXLEN,"test_dilitium");
    // 初始化统一槽位式 NTT 算子（OP_ntt_init）
    MLDSA_init();

    for(i = 0; i < NTESTS; ++i) {
      OP_trng(m, MLEN);

      reset_max_heap_usage();
      MLDSA_crypto_sign_keypair(level, pk, sk);
      max_heap_usage = get_max_heap_usage();
      printf("Max heap usage after keypair: %zu bytes\n", max_heap_usage);

      reset_max_heap_usage();
      MLDSA_crypto_sign_ctx(level, sm, &smlen, m, MLEN, ctx, CTXLEN, sk);
      max_heap_usage = get_max_heap_usage();
      printf("Max heap usage after signing: %zu bytes\n", max_heap_usage);

      reset_max_heap_usage();
      ret = MLDSA_crypto_sign_open_ctx(level, m2, &mlen, sm, smlen, ctx, CTXLEN, pk);
      max_heap_usage = get_max_heap_usage();
      printf("Max heap usage after verification: %zu bytes\n", max_heap_usage);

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

      // OP_trng((uint8_t *)&j, sizeof(j));
      // do {
      //   OP_trng(&b, 1);
      // } while(!b);
      // sm[j % (MLEN + CRYPTO_BYTES)] += b;
      // ret = MLDSA_crypto_sign_open_ctx(level, m2, &mlen, sm, smlen, ctx, CTXLEN, pk);
      // if(!ret) {
      //   fprintf(stderr, "Trivial forgeries possible\n");
      //   return -1;
      // }
    }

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

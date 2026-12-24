#include "malloc.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "mem/malloc.h"
#include "operator_interface.h"
#include "params.h"

#define NTESTS 1

#define SEC_LEVEL       MLKEM_512
// #define SEC_LEVEL       MLKEM_768
// #define SEC_LEVEL       MLKEM_1024

extern mlkem_level_t g_curr_level;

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

  printf("KYBER_SECRETKEYBYTES:  %d\n",KYBER_SECRETKEYBYTES);
  printf("KYBER_PUBLICKEYBYTES:  %d\n",KYBER_PUBLICKEYBYTES);
  printf("KYBER_CIPHERTEXTBYTES: %d\n",KYBER_CIPHERTEXTBYTES);

  return 0;
}

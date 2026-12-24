#ifndef SCLOUDPLUS_PACK_H
#define SCLOUDPLUS_PACK_H

#include <stddef.h>
#include <stdint.h>

void pack_sk(const uint16_t *S, uint8_t *sk);
void unpack_sk(const uint8_t *sk, uint16_t *S);
void pack_pk(const uint16_t *B, uint8_t *pk);
void unpack_pk(const uint8_t *pk, uint16_t *B);
void pack_c1(const uint16_t *C, uint8_t *out);
void unpack_c1(const uint8_t *in, uint16_t *C);
void pack_c2(const uint16_t *C, uint8_t *out);
void unpack_c2(const uint8_t *in, uint16_t *C);
void unpack_q10_linear(const uint8_t *in, size_t count, uint16_t *out);

#endif

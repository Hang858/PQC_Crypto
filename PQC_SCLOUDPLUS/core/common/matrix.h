#ifndef SCLOUDPLUS_MATRIX_H
#define SCLOUDPLUS_MATRIX_H

#include <stdint.h>

void mat_add(const uint16_t *lhs, const uint16_t *rhs, int len, uint16_t *out);
void mat_sub(const uint16_t *lhs, const uint16_t *rhs, int len, uint16_t *out);
int mul_as_e(const uint8_t *seedA, const uint16_t *S, const uint16_t *E, uint16_t *B);
int mul_sa_e(const uint8_t *seedA, const uint16_t *S, const uint16_t *E, uint16_t *C);
int mul_sb_e(const uint16_t *S, const uint16_t *B, const uint16_t *E, uint16_t *out);
int mul_cs(const uint16_t *C, const uint16_t *S, uint16_t *out);

#endif

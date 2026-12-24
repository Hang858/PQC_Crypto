#ifndef VERIFY_H
#define VERIFY_H

#include "params.h"
#include <stddef.h>
#include <stdint.h>

/* Returns 0 if a and b are equal, 1 otherwise (constant time). */
int verify(const uint8_t *a, const uint8_t *b, size_t len);

/* Copies len bytes from x to r iff b == 1; b must be 0 or 1 (constant time). */
void cmov(uint8_t *r, const uint8_t *x, size_t len, uint8_t b);

/* Copies v to *r iff b == 1; b must be 0 or 1 (constant time). */
void cmov_int16(int16_t *r, int16_t v, uint16_t b);

/* Zeroizes len bytes using volatile stores so the compiler cannot elide it. */
void verify_zeroize(void *ptr, size_t len);

#endif

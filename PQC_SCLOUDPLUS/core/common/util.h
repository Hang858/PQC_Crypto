#ifndef SCLOUDPLUS_UTIL_H
#define SCLOUDPLUS_UTIL_H

#include <stddef.h>
#include <stdint.h>

uint8_t scloudplus_verify(const uint8_t *a, const uint8_t *b, size_t len);
void scloudplus_cmov(uint8_t *r, const uint8_t *a, const uint8_t *b, size_t len, uint8_t mask);
void scloudplus_secure_zeroize(void *ptr, size_t len);

#endif

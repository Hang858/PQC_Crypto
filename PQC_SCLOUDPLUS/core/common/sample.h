#ifndef SCLOUDPLUS_SAMPLE_H
#define SCLOUDPLUS_SAMPLE_H

#include <stddef.h>
#include <stdint.h>

int sample_s(const uint8_t *seed, size_t seedlen, uint16_t *s);
int sample_sp(const uint8_t *seed, size_t seedlen, uint16_t *sp);
int sample_e(const uint8_t *seed, size_t seedlen, uint16_t *e);
int sample_e12(const uint8_t *seed, size_t seedlen, uint16_t *e1, uint16_t *e2);

#endif

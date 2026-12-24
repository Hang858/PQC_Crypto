#ifndef SCLOUDPLUS_KEM_H
#define SCLOUDPLUS_KEM_H

#include <stdint.h>

int scloud_kemkeygen(uint8_t *pk, uint8_t *sk);
int scloud_kemencaps(const uint8_t *pk, uint8_t *ctx, uint8_t *ss);
int scloud_kemdecaps(const uint8_t *sk, const uint8_t *ctx, uint8_t *ss);

#endif

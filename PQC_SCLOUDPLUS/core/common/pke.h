#ifndef SCLOUDPLUS_PKE_H
#define SCLOUDPLUS_PKE_H

#include <stdint.h>

int pke_keygen(uint8_t *pk, uint8_t *sk);
int pke_enc(const uint8_t *pk, const uint8_t *m, const uint8_t *coins, uint8_t *ct);
int pke_dec(const uint8_t *sk, const uint8_t *ct, uint8_t *m);

#endif

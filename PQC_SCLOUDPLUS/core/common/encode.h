#ifndef SCLOUDPLUS_ENCODE_H
#define SCLOUDPLUS_ENCODE_H

#include <stdint.h>

typedef struct {
    int32_t real;
    int32_t imag;
} Complex;

void msg_encode(const uint8_t *msg, uint16_t *matrix);
int msg_decode(const uint16_t *matrix, uint8_t *msg);

#endif

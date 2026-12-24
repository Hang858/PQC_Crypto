#ifndef LAC_SYMMETRIC_H
#define LAC_SYMMETRIC_H
#include <stddef.h>
#include <stdint.h>
#include "operator_interface.h"
#include "params.h"

typedef struct {
#if BIT_USE_SHAKE
    uint64_t state[OP_STATE_SIZE_SHA3 / 8];
    int status;
#else
    uint8_t input[KEM_SEED_LEN_BYTES + 2 + 5];
    size_t used;
    uint32_t block;
#endif
} xof128_stream;

int bit_xof(unsigned long long out_bits, const uint8_t *msg,
            unsigned long long in_bits, uint8_t *out);
void bit_xof128_stream_init(xof128_stream *s, const uint8_t *seed, size_t len, uint8_t nonce);
int bit_xof128_stream_squeeze(xof128_stream *s, uint8_t *out, size_t len);
void bit_xof128_stream_release(xof128_stream *s);
#endif

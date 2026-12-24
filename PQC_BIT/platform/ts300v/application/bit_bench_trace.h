#ifndef BIT_BENCH_TRACE_H
#define BIT_BENCH_TRACE_H

#include <stdint.h>

extern uint32_t bit_bench_keygen_attempts;
extern uint32_t bit_bench_sign_attempts;
extern uint32_t bit_bench_mask_attempts;

#define BIT_BENCH_COUNT(counter) (++(counter))

#endif

#include "reduce.h"

/* Core modular reduction helpers are defined as static inline in reduce.h
 * to eliminate per-coefficient cross-TU call overhead on embedded targets. */
typedef int mldsa_reduce_tu_nonempty_t;

#ifndef REDUCE_H
#define REDUCE_H

#include "params.h"
#include <stdint.h>

#define KYBER_MONT (-1044) /* 2^16 mod q */
#define KYBER_QINV (-3327) /* q^-1 mod 2^16 */

static inline int16_t montgomery_reduce(int32_t a) {
    int16_t t = (int16_t)((int16_t)a * KYBER_QINV);
    return (int16_t)((a - (int32_t)t * KYBER_Q) >> 16);
}

static inline int16_t barrett_reduce(int16_t a) {
    const int16_t v = ((1 << 26) + KYBER_Q / 2) / KYBER_Q;
    int16_t t = (int16_t)(((int32_t)v * a + (1 << 25)) >> 26);
    t = (int16_t)(t * KYBER_Q);
    return (int16_t)(a - t);
}

/* Maps [-Q, Q-1] to [0, Q-1] without branches. */
static inline int16_t caddq(int16_t a) {
    return (int16_t)(a + ((a >> 15) & KYBER_Q));
}

/* Maps [-Q, 2Q-1] to [0, Q-1] without branches or division. */
static inline int16_t freeze_near_q(int32_t x) {
    x += (x >> 31) & KYBER_Q;
    x -= KYBER_Q;
    x += (x >> 31) & KYBER_Q;
    return (int16_t)x;
}

#endif

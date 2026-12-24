#ifndef REDUCE_H
#define REDUCE_H
#include "params.h"
#include <stdint.h>

#define MONT (-4186625) /* 2^32 % Q */
#define QINV 58728449   /* q^(-1) mod 2^32 */

/*************************************************
* Name:        montgomery_reduce
*
* Description: For finite field element a with -2^{31}Q <= a <= Q*2^31,
*              compute r == a*2^{-32} (mod Q) such that -Q < r < Q.
**************************************************/
static inline int32_t montgomery_reduce(int64_t a) {
    int32_t t;

    t = (int32_t)((uint64_t)a * (uint64_t)QINV);
    t = (int32_t)((a - (int64_t)t * Q) >> 32);
    return t;
}

/*************************************************
* Name:        reduce32
*
* Description: For finite field element a with a <= 2^{31} - 2^{22} - 1,
*              compute r == a (mod Q) such that -6283008 <= r <= 6283008.
**************************************************/
static inline int32_t reduce32(int32_t a) {
    int32_t t;

    t = (a + (1 << 22)) >> 23;
    t = a - t * Q;
    return t;
}

/*************************************************
* Name:        caddq
*
* Description: Branchless conditional add of Q if input coefficient is negative.
**************************************************/
static inline int32_t caddq(int32_t a) {
    a += (a >> 31) & Q;
    return a;
}

/*************************************************
* Name:        freeze
*
* Description: Branchless reduction to canonical representative in [0, Q-1].
**************************************************/
static inline int32_t freeze(int32_t a) {
    a = reduce32(a);
    a = caddq(a);
    return a;
}

#endif

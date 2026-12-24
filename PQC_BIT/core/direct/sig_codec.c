/*
 * Signature wire codec (BiT-fixed LSB-first format) with scalar-register bit buffers
 * and fused bounds checking on both Sign (pack_sig_checked) and Verify (unpack_sig_verify).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "endian.h"
#include "packing.h"

BIT_STATIC_ASSERT(BIT_MODE == 128 && BIT_Q == 7681 && BIT_SIG_RICE_K == 7 &&
                  BIT_H_INF == 3 && BIT_SIGNBYTES == 1454, standard_bit128_only);
BIT_STATIC_ASSERT(BIT_RESPONSE_COEFF_BOUND == 8099 && BIT_RESPONSE_COEFF_BOUND / BIT_Q == 1,
                  bit128_sign_coeff_bound);
BIT_STATIC_ASSERT((BIT_N % 64) == 0 &&
                  (uint64_t)64U * BIT_RESPONSE_COEFF_BOUND * BIT_RESPONSE_COEFF_BOUND <= UINT32_MAX,
                  bit128_sign_block64_u32);
BIT_STATIC_ASSERT(BIT_VERIFY_RESPONSE_COEFF_BOUND < BIT_Q &&
                  BIT_VERIFY_RESPONSE_COEFF_BOUND <= BIT_RESPONSE_COEFF_BOUND &&
                  (uint64_t)BIT_N * BIT_VERIFY_RESPONSE_COEFF_BOUND *
                  BIT_VERIFY_RESPONSE_COEFF_BOUND <= UINT32_MAX, verify_bounds);

typedef struct {
    uint8_t *p, *end;
    uint32_t word;
    unsigned bits;
} writer;

static inline int put_w(writer *w, uint32_t code, unsigned len)
{
    uint32_t word = w->word | (code << w->bits);
    unsigned total = w->bits + len;
    if (total >= 32U) {
        if (w->end - w->p < 4)
            return -1;
        store32_le(w->p, word);
        w->p += 4;
        word = code >> (32U - w->bits);
        total -= 32U;
    }
    w->bits = total;
    w->word = word;
    return 0;
}

static __attribute__((noinline)) int put_long_slow(writer *w, uint32_t fixed, unsigned q)
{
    if (put_w(w, fixed, 8U))
        return -1;
    while (q >= 31U) {
        if (put_w(w, 0U, 31U))
            return -1;
        q -= 31U;
    }
    return put_w(w, 1U << q, q + 1U);
}

static inline unsigned zigzag(int32_t v)
{
    uint32_t x = (uint32_t)v;
    return (x << 1) ^ (0U - (x >> 31));
}

/* Scalar-register PUT macro avoids taking &w in the hot loop (zero stack spills on RV32). */
#define PUT_REG(code_expr, len_expr)                                   \
    do {                                                               \
        uint32_t _code = (code_expr);                                  \
        unsigned _len = (len_expr);                                    \
        uint32_t _nw = word | (_code << bits);                         \
        unsigned _tot = bits + _len;                                   \
        if (_tot >= 32U) {                                             \
            if (end - p < 4)                                           \
                return -1;                                             \
            store32_le(p, _nw);                                        \
            p += 4;                                                    \
            _nw = _code >> (32U - bits);                               \
            _tot -= 32U;                                               \
        }                                                              \
        bits = _tot;                                                   \
        word = _nw;                                                    \
    } while (0)

static inline __attribute__((always_inline))
int encode_sig(uint8_t *sig, const polyvecm1 *z, const polyveck *h,
               const uint8_t *challenge, int check_bounds)
{
    memcpy(sig, challenge, BIT_CHALLENGEBYTES);
    uint8_t *p = sig + BIT_CHALLENGEBYTES;
    uint8_t *const end = sig + BIT_SIGNBYTES;
    uint32_t word = 0;
    unsigned bits = 0;
    uint64_t z_norm = 0;
    uint32_t hints = 0;
    uint32_t nonzero = 0;

    for (int i = 0; i <= BIT_L; i++) {
        const poly_coeff_t *zc = z->vec[i].coeffs;
        for (int blk = 0; blk < BIT_N; blk += 64) {
            uint32_t blk_norm = 0;
            for (int j = 0; j < 64; j++) {
                uint32_t x = (uint32_t)(int32_t)zc[blk + j];
                uint32_t sign = x >> 31;
                uint32_t mag = (x ^ (0U - sign)) + sign;
                if (mag > BIT_RESPONSE_COEFF_BOUND)
                    return -1;
                if (check_bounds) {
                    blk_norm += mag * mag;
                    nonzero |= (uint32_t)(mag != 0U) & (uint32_t)(mag != BIT_Q);
                }
                unsigned q = mag >> 7;
                uint32_t fixed = (sign << 7) | (mag & 127U);
                if (__builtin_expect(q <= 22U, 1)) {
                    PUT_REG(fixed | (1U << (8U + q)), 9U + q);
                } else {
                    writer w = {p, end, word, bits};
                    if (put_long_slow(&w, fixed, q))
                        return -1;
                    p = w.p;
                    word = w.word;
                    bits = w.bits;
                }
            }
            if (check_bounds)
                z_norm += blk_norm;
        }
    }

    for (int i = 0; i < BIT_K; i++) {
        const poly_coeff_t *hc = h->vec[i].coeffs;
        for (int j = 0; j < BIT_N; j += 2) {
            int32_t h0 = hc[j];
            int32_t h1 = hc[j + 1];
            unsigned a = zigzag(h0);
            unsigned b = zigzag(h1);
            if (a > 6U || b > 6U)
                return -1;
            if (check_bounds)
                hints += (uint32_t)(h0 * h0 + h1 * h1);
            uint32_t code;
            unsigned len;
            if (!(a | b)) {
                code = 0U;
                len = 1U;
            } else if (!a) {
                code = 3U | (1U << (b + 1U));
                len = 2U + b;
            } else {
                code = 1U | (1U << (a + 1U)) | (1U << (a + b + 2U));
                len = 3U + a + b;
            }
            PUT_REG(code, len);
        }
    }

    if (check_bounds && (!nonzero || hints > BIT_H_L2_BOUND_SQ ||
        z_norm + (uint64_t)BIT_GAMMA2 * BIT_GAMMA2 * hints > BIT_SIGNATURE_L2_BOUND_SQ))
        return -1;

    unsigned bytes = (bits + 7U) >> 3;
    if ((size_t)(end - p) < bytes)
        return -1;
    for (unsigned j = 0; j < bytes; j++)
        *p++ = (uint8_t)(word >> (8U * j));
    memset(p, 0, (size_t)(end - p));
    return 0;
}
#undef PUT_REG

int pack_sig(uint8_t *sig, const polyvecm1 *z, const polyveck *h, const uint8_t *challenge)
{
    return encode_sig(sig, z, h, challenge, 0);
}

int BIT_NAMESPACE(pack_sig_checked)(uint8_t *sig, const polyvecm1 *z, const polyveck *h,
                                    const uint8_t *challenge)
{
    return encode_sig(sig, z, h, challenge, 1);
}

typedef struct {
    const uint8_t *p, *end;
    uint32_t word;
    unsigned bits;
} reader;

static inline unsigned zeros8(uint32_t x)
{
    if (x & 3U)
        return (x & 1U) ^ 1U;
    if (x & 12U)
        return 2U + !(x & 4U);
    if (x & 48U)
        return 4U + !(x & 16U);
    return 6U + !(x & 64U);
}

static __attribute__((noinline)) int long_quotient_slow(reader *r)
{
    unsigned q = 0;
    while (!(r->word & 255U)) {
        if (r->bits < 8U) {
            if (r->end - r->p >= 2) {
                r->word |= (uint32_t)load16_le(r->p) << r->bits;
                r->p += 2;
                r->bits += 16U;
            } else if (r->p != r->end) {
                r->word |= (uint32_t)*r->p++ << r->bits;
                r->bits += 8U;
            }
            if (r->bits < 8U && !r->word)
                return -1;
            continue;
        }
        r->bits -= 8U;
        r->word >>= 8;
        q += 8U;
        if (q > BIT_SIG_RICE_MAX_Q)
            return -1;
    }
    unsigned n = zeros8(r->word);
    r->bits -= n + 1U;
    r->word >>= n + 1U;
    return (int)(q + n);
}

/* Scalar-register refill avoids taking &r in the hot loop (zero stack spills on RV32). */
#define REFILL_REG()                                            \
    do {                                                        \
        if (bits <= 16U) {                                      \
            if (__builtin_expect(end - p >= 2, 1)) {            \
                word |= (uint32_t)load16_le(p) << bits;         \
                p += 2;                                         \
                bits += 16U;                                    \
            } else if (p != end) {                              \
                word |= (uint32_t)*p++ << bits;                 \
                bits += 8U;                                     \
            }                                                   \
        }                                                       \
    } while (0)

static inline __attribute__((always_inline))
int decode(polyvecm1 *z, polyveck *h, uint8_t *challenge, const uint8_t *sig, int verify)
{
    memcpy(challenge, sig, BIT_CHALLENGEBYTES);
    const uint8_t *p = sig + BIT_CHALLENGEBYTES;
    const uint8_t *const end = sig + BIT_SIGNBYTES;
    uint32_t word = 0;
    unsigned bits = 0;
    const unsigned bound = verify ? BIT_VERIFY_RESPONSE_COEFF_BOUND : BIT_RESPONSE_COEFF_BOUND;
    uint64_t norm = 0;
    uint32_t hints = 0, nonzero = 0;

    for (int i = 0; i <= BIT_L; i++) {
        poly_coeff_t *zc = z->vec[i].coeffs;
        uint32_t part = 0;
        for (int j = 0; j < BIT_N; j++) {
            REFILL_REG();
            if (__builtin_expect(bits < 9U, 0))
                return -1;
            uint32_t fixed = word & 255U;
            word >>= 8;
            bits -= 8U;
            unsigned q;
            if (__builtin_expect(word & 1U, 1)) {
                q = 0U;
                word >>= 1;
                bits -= 1U;
            } else if (__builtin_expect(word & 255U, 1)) {
                q = zeros8(word);
                word >>= q + 1U;
                bits -= q + 1U;
            } else {
                reader r = {p, end, word, bits};
                int v = long_quotient_slow(&r);
                if (v < 0)
                    return -1;
                p = r.p;
                word = r.word;
                bits = r.bits;
                q = (unsigned)v;
            }
            uint32_t mag = (fixed & 127U) | (q << 7);
            unsigned sign = fixed >> 7;
            if (__builtin_expect(mag > bound || mag < sign, 0))
                return -1;
            int mask = -(int)sign;
            zc[j] = (poly_coeff_t)(((int)mag ^ mask) - mask);
            if (verify) {
                part += mag * mag;
                nonzero |= mag;
            }
        }
        norm += part;
    }

    for (int i = 0; i < BIT_K; i++) {
        poly_coeff_t *hc = h->vec[i].coeffs;
        for (int j = 0; j < BIT_N; j += 2) {
            REFILL_REG();
            uint32_t t = word >> 1;
            if (!(word & 1U)) {
                if (__builtin_expect(!bits, 0))
                    return -1;
                word = t;
                bits--;
                hc[j] = 0;
                hc[j + 1] = 0;
                continue;
            }
            if (__builtin_expect(!(t & 127U), 0))
                return -1;
            unsigned a = zeros8(t);
            t >>= a + 1U;
            if (__builtin_expect(!(t & 127U), 0))
                return -1;
            unsigned raw = zeros8(t), b = raw + (a == 0U);
            unsigned len = 3U + a + raw;
            if (__builtin_expect(b > 6U || len > bits, 0))
                return -1;
            word >>= len;
            bits -= len;
            int x = (int)(a >> 1) ^ -(int)(a & 1U);
            int y = (int)(b >> 1) ^ -(int)(b & 1U);
            hc[j] = (poly_coeff_t)x;
            hc[j + 1] = (poly_coeff_t)y;
            hints += (unsigned)(x * x + y * y);
        }
    }

    if (word)
        return -1;
    while (p != end)
        if (*p++)
            return -1;
    if (verify && (!nonzero || hints > BIT_H_L2_BOUND_SQ ||
        norm + (uint64_t)BIT_GAMMA2 * BIT_GAMMA2 * hints > BIT_SIGNATURE_L2_BOUND_SQ))
        return -1;
    return 0;
}
#undef REFILL_REG

int unpack_sig(polyvecm1 *z, polyveck *h, uint8_t *challenge, const uint8_t *sig)
{
    return decode(z, h, challenge, sig, 0);
}

int unpack_sig_verify(polyvecm1 *z, polyveck *h, uint8_t *challenge, const uint8_t *sig)
{
    return decode(z, h, challenge, sig, 1);
}

#include "encode.h"
#include "parameters.h"
#include "malloc.h"
#include "util.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Per-level scratch in bddbwn(n): y1[q], y2[q], zin[q], z[q], out1[h] = 6*q Complex.
 * Sum over n=128..4: 6*(32+16+8+4+2+1) = 378 Complex (3,024 B) + target[64] + lattice[64]. */
#define BDDBWN_SCRATCH_MAX 384u

static inline Complex complex_add(Complex a, Complex b)
{
    Complex r;
    r.real = a.real + b.real;
    r.imag = a.imag + b.imag;
    return r;
}

static inline Complex complex_sub(Complex a, Complex b)
{
    Complex r;
    r.real = a.real - b.real;
    r.imag = a.imag - b.imag;
    return r;
}

static inline Complex complex_mul_phi(Complex z)
{
    Complex r;
    r.real = z.real - z.imag;
    r.imag = z.real + z.imag;
    return r;
}

static inline Complex complex_mul_phi_inv(Complex z)
{
    Complex r;
    r.real = (z.real + z.imag) >> 1;
    r.imag = (z.imag - z.real) >> 1;
    return r;
}

static inline Complex complex_mul_one_minus_i(Complex z)
{
    Complex r;
    r.real = z.real + z.imag;
    r.imag = z.imag - z.real;
    return r;
}

static inline int32_t scaled_round_to_int(int32_t value, unsigned int scale_bits)
{
    return (value + ((int32_t)1 << (scale_bits - 1u))) >> scale_bits;
}

static inline int32_t round_to_scaled_integer(int32_t value, unsigned int scale_bits)
{
    int32_t rounded = scaled_round_to_int(value, scale_bits);
    return (int32_t)((uint32_t)rounded << scale_bits);
}

static inline uint32_t mask_bits(unsigned int bits)
{
    return (1u << bits) - 1u;
}

static inline uint32_t mod_pow2(int32_t value, unsigned int bits)
{
    return ((uint32_t)value) & mask_bits(bits);
}

static inline uint32_t ct_mask_u64_lt(uint64_t lhs, uint64_t rhs)
{
    uint64_t diff = lhs - rhs;
    uint64_t borrow = ((~lhs & rhs) | (~(lhs ^ rhs) & diff)) >> 63;
    return 0u - (uint32_t)borrow;
}

static inline int32_t ct_select_i32(int32_t lhs, int32_t rhs, uint32_t mask)
{
    return (int32_t)((((uint32_t)lhs) & mask) | (((uint32_t)rhs) & ~mask));
}

static inline Complex ct_select_complex(Complex lhs, Complex rhs, uint32_t mask)
{
    Complex r;
    r.real = ct_select_i32(lhs.real, rhs.real, mask);
    r.imag = ct_select_i32(lhs.imag, rhs.imag, mask);
    return r;
}

static inline unsigned int popcount_u32(uint32_t value)
{
#if defined(__GNUC__) || defined(__clang__)
    return (unsigned int)__builtin_popcount(value);
#else
    value = value - ((value >> 1) & 0x55555555u);
    value = (value & 0x33333333u) + ((value >> 2) & 0x33333333u);
    value = (value + (value >> 4)) & 0x0F0F0F0Fu;
    return (unsigned int)((value * 0x01010101u) >> 24);
#endif
}

static inline unsigned int real_bits(unsigned int bits)
{
    return (bits + 1u) >> 1;
}

static inline unsigned int chunk_bits(size_t index, unsigned int tau, uint8_t is_rbw)
{
    return (unsigned int)(2u * tau - popcount_u32((uint32_t)index) - (unsigned int)is_rbw);
}

static uint32_t load_bits_le(const uint8_t *src, size_t bit_offset, unsigned int bits)
{
    uint32_t value = 0u;
    for (unsigned int i = 0; i < bits; i++) {
        size_t pos = bit_offset + i;
        value |= ((uint32_t)((src[pos >> 3] >> (pos & 7u)) & 1u)) << i;
    }
    return value;
}

static void store_bits_le(uint8_t *dst, size_t bit_offset, uint32_t value, unsigned int bits)
{
    for (unsigned int i = 0; i < bits; i++) {
        size_t pos = bit_offset + i;
        dst[pos >> 3] |= (uint8_t)(((value >> i) & 1u) << (pos & 7u));
    }
}

static uint64_t squared_distance(const Complex *lhs, const Complex *rhs, int size)
{
    uint64_t sum = 0u;
    for (int i = 0; i < size; i++) {
        int32_t dr = lhs[i].real - rhs[i].real;
        int32_t di = lhs[i].imag - rhs[i].imag;
        sum += (uint64_t)((int64_t)dr * (int64_t)dr + (int64_t)di * (int64_t)di);
    }
    return sum;
}

static void bddbwn(const Complex *t, Complex *y, int n,
                   unsigned int scale_bits, Complex *scratch)
{
    if (n == 4) {
        Complex y1_0, y2_0, z1_0, z2_0, o1_1, o2_0;
        y1_0.real = round_to_scaled_integer(t[0].real, scale_bits);
        y1_0.imag = round_to_scaled_integer(t[0].imag, scale_bits);
        y2_0.real = round_to_scaled_integer(t[1].real, scale_bits);
        y2_0.imag = round_to_scaled_integer(t[1].imag, scale_bits);

        Complex zin1 = complex_mul_one_minus_i(complex_sub(t[1], y1_0));
        z1_0.real = round_to_scaled_integer(zin1.real, scale_bits + 1u) >> 1;
        z1_0.imag = round_to_scaled_integer(zin1.imag, scale_bits + 1u) >> 1;
        o1_1 = complex_add(y1_0, complex_mul_phi(z1_0));

        Complex zin2 = complex_mul_one_minus_i(complex_sub(t[0], y2_0));
        z2_0.real = round_to_scaled_integer(zin2.real, scale_bits + 1u) >> 1;
        z2_0.imag = round_to_scaled_integer(zin2.imag, scale_bits + 1u) >> 1;
        o2_0 = complex_add(y2_0, complex_mul_phi(z2_0));

        int32_t d1r0 = y1_0.real - t[0].real, d1i0 = y1_0.imag - t[0].imag;
        int32_t d1r1 = o1_1.real - t[1].real, d1i1 = o1_1.imag - t[1].imag;
        uint64_t dist1 = (uint64_t)((int64_t)d1r0 * d1r0 + (int64_t)d1i0 * d1i0 +
                                    (int64_t)d1r1 * d1r1 + (int64_t)d1i1 * d1i1);

        int32_t d2r0 = o2_0.real - t[0].real, d2i0 = o2_0.imag - t[0].imag;
        int32_t d2r1 = y2_0.real - t[1].real, d2i1 = y2_0.imag - t[1].imag;
        uint64_t dist2 = (uint64_t)((int64_t)d2r0 * d2r0 + (int64_t)d2i0 * d2i0 +
                                    (int64_t)d2r1 * d2r1 + (int64_t)d2i1 * d2i1);

        uint32_t use1 = ct_mask_u64_lt(dist1, dist2);
        y[0] = ct_select_complex(y1_0, o2_0, use1);
        y[1] = ct_select_complex(o1_1, y2_0, use1);
        return;
    }
    if (n == 2) {
        y[0].real = round_to_scaled_integer(t[0].real, scale_bits);
        y[0].imag = round_to_scaled_integer(t[0].imag, scale_bits);
        return;
    }

    const int half = n >> 1;
    const int quarter = half >> 1;
    const Complex *t1 = t;
    const Complex *t2 = t + quarter;

    Complex *y1   = scratch;
    Complex *y2   = y1 + quarter;
    Complex *zin  = y2 + quarter;
    Complex *z    = zin + quarter;
    Complex *out1 = z + quarter;
    Complex *next = out1 + half;

    bddbwn(t1, y1, half, scale_bits, next);
    bddbwn(t2, y2, half, scale_bits, next);

    for (int i = 0; i < quarter; i++) {
        zin[i] = complex_mul_one_minus_i(complex_sub(t2[i], y1[i]));
    }
    bddbwn(zin, z, half, scale_bits + 1u, next);
    for (int i = 0; i < quarter; i++) {
        Complex z_al;
        z_al.real = z[i].real >> 1;
        z_al.imag = z[i].imag >> 1;
        out1[i] = y1[i];
        out1[quarter + i] = complex_add(y1[i], complex_mul_phi(z_al));
    }
    uint64_t dist1 = squared_distance(out1, t, half);

    for (int i = 0; i < quarter; i++) {
        zin[i] = complex_mul_one_minus_i(complex_sub(t1[i], y2[i]));
    }
    bddbwn(zin, z, half, scale_bits + 1u, next);
    for (int i = 0; i < quarter; i++) {
        Complex z_al;
        z_al.real = z[i].real >> 1;
        z_al.imag = z[i].imag >> 1;
        y[i] = complex_add(y2[i], complex_mul_phi(z_al));
        y[quarter + i] = y2[i];
    }
    uint64_t dist2 = squared_distance(y, t, half);

    uint32_t use_out1 = ct_mask_u64_lt(dist1, dist2);
    for (int i = 0; i < half; i++) {
        y[i] = ct_select_complex(out1[i], y[i], use_out1);
    }
}

static void apply_bw_layers(Complex *v, size_t bw_complex)
{
    for (size_t stride = 1u; stride < bw_complex; stride <<= 1) {
        for (size_t base = 0u; base < bw_complex; base += (stride << 1)) {
            for (size_t offset = 0u; offset < stride; offset++) {
                v[base + stride + offset] =
                    complex_add(v[base + offset], complex_mul_phi(v[base + stride + offset]));
            }
        }
    }
}

static void undo_bw_layers(Complex *w, size_t bw_complex)
{
    for (size_t stride = bw_complex >> 1; stride > 0u; stride >>= 1) {
        for (size_t base = 0u; base < bw_complex; base += (stride << 1)) {
            for (size_t offset = 0u; offset < stride; offset++) {
                w[base + stride + offset] =
                    complex_mul_phi_inv(complex_sub(w[base + stride + offset], w[base + offset]));
            }
        }
    }
}

static void reduce_labels_mod_2tau(Complex *v, size_t bw_complex, unsigned int tau)
{
    for (size_t i = 0u; i < bw_complex; i++) {
        v[i].real = (int32_t)mod_pow2(v[i].real, tau);
        v[i].imag = (int32_t)mod_pow2(v[i].imag, tau);
    }
}

static void adjust_delabel_output(Complex *v, size_t bw_complex,
                                  unsigned int scale_bits, unsigned int tau, uint8_t is_rbw)
{
    for (size_t j = 0u; j < bw_complex; j++) {
        unsigned int bits = chunk_bits(j, tau, is_rbw);
        unsigned int real_mod_bits = real_bits(bits);
        unsigned int imag_mod_bits = bits - real_mod_bits;
        int32_t imag_value = scaled_round_to_int(v[j].imag, scale_bits);
        int32_t imag_reduced = (int32_t)mod_pow2(imag_value, imag_mod_bits);
        int32_t real_reduced = (int32_t)mod_pow2(
            scaled_round_to_int(v[j].real, scale_bits) - (imag_value - imag_reduced),
            real_mod_bits);
        v[j].real = real_reduced;
        v[j].imag = imag_reduced;
    }
}

static inline int32_t center_q_coefficient(uint16_t value)
{
    uint32_t reduced = (uint32_t)(value & SCLOUDPLUS_Q_MASK);
    uint32_t subtract = (reduced >> (SCLOUDPLUS_LOGQ - 1u)) << SCLOUDPLUS_LOGQ;
    return (int32_t)reduced - (int32_t)subtract;
}

void msg_encode(const uint8_t *msg, uint16_t *matrix)
{
    const size_t bw_complex = SCLOUDPLUS_BW_COMPLEX;
    const size_t bw_n = SCLOUDPLUS_BW_N;
    const unsigned int tau = SCLOUDPLUS_TAU;
    const uint8_t is_rbw = SCLOUDPLUS_IS_RBW;
    const unsigned int shift = SCLOUDPLUS_LOGQ - SCLOUDPLUS_MSG_SCALE_BITS;
    Complex v[SCLOUDPLUS_MAX_BW_COMPLEX];

    memset(matrix, 0, (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_NBAR * sizeof(uint16_t));

    for (size_t block = 0u; block < SCLOUDPLUS_SUBM; block++) {
        size_t bit_offset = block * SCLOUDPLUS_MU;
        for (size_t j = 0u; j < bw_complex; j++) {
            unsigned int bits = chunk_bits(j, tau, is_rbw);
            unsigned int re_bits = real_bits(bits);
            uint32_t packed = load_bits_le(msg, bit_offset, bits);
            v[j].real = (int32_t)(packed & mask_bits(re_bits));
            v[j].imag = (int32_t)(packed >> re_bits);
            bit_offset += bits;
        }
        apply_bw_layers(v, bw_complex);
        reduce_labels_mod_2tau(v, bw_complex, tau);
        if (is_rbw) {
            for (size_t i = 0u; i < bw_complex; i++) {
                v[i] = complex_mul_phi(v[i]);
            }
        }
        size_t pos = block * bw_n;
        for (size_t i = 0u; i < bw_complex; i++) {
            matrix[pos + (i << 1)]      = (uint16_t)((((uint32_t)v[i].real) << shift) & SCLOUDPLUS_Q_MASK);
            matrix[pos + (i << 1) + 1u] = (uint16_t)((((uint32_t)v[i].imag) << shift) & SCLOUDPLUS_Q_MASK);
        }
    }
    scloudplus_secure_zeroize(v, sizeof(v));
}

int msg_decode(const uint16_t *matrix, uint8_t *msg)
{
    const size_t bw_complex = SCLOUDPLUS_BW_COMPLEX;
    const size_t bw_n = SCLOUDPLUS_BW_N;
    const unsigned int tau = SCLOUDPLUS_TAU;
    const uint8_t is_rbw = SCLOUDPLUS_IS_RBW;
    const size_t scratch_elems = 3u * bw_n; /* exact upper bound: 6*(bw_n/4)*2 = 3*bw_n */
    const size_t ws_elems = 2u * bw_complex + scratch_elems;
    Complex *ws = (Complex *)malloc(ws_elems * sizeof(Complex));

    if (ws == NULL) {
        return -1;
    }

    Complex *target = ws;
    Complex *lattice = target + bw_complex;
    Complex *scratch = lattice + bw_complex;

    memset(msg, 0, SCLOUDPLUS_SS);

    for (size_t block = 0u; block < SCLOUDPLUS_SUBM; block++) {
        unsigned int scale_bits = SCLOUDPLUS_LOGQ - SCLOUDPLUS_MSG_SCALE_BITS;
        size_t pos = block * bw_n;
        for (size_t i = 0u; i < bw_complex; i++) {
            target[i].real = center_q_coefficient(matrix[pos + (i << 1)]);
            target[i].imag = center_q_coefficient(matrix[pos + (i << 1) + 1u]);
        }
        if (is_rbw) {
            for (size_t i = 0u; i < bw_complex; i++) {
                target[i] = complex_mul_one_minus_i(target[i]);
            }
            scale_bits += 1u;
        }
        bddbwn(target, lattice, (int)bw_n, scale_bits, scratch);
        undo_bw_layers(lattice, bw_complex);
        adjust_delabel_output(lattice, bw_complex, scale_bits, tau, is_rbw);

        size_t bit_offset = block * SCLOUDPLUS_MU;
        for (size_t j = 0u; j < bw_complex; j++) {
            unsigned int bits = chunk_bits(j, tau, is_rbw);
            unsigned int re_bits = real_bits(bits);
            uint32_t packed = ((uint32_t)lattice[j].imag << re_bits) | (uint32_t)lattice[j].real;
            store_bits_le(msg, bit_offset, packed, bits);
            bit_offset += bits;
        }
    }

    scloudplus_secure_zeroize(ws, ws_elems * sizeof(Complex));
    free(ws);
    return 0;
}

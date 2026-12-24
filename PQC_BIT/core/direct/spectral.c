/*
 * Copyright (c) 2026 Hang Zhang.
 * Constant-time fixed-point FFT spectral norm bound check for KeyGen.
 */
#include "spectral.h"
#include "ct.h"
#include "u128.h"
#include "spectral_roots.h"
#include <stdlib.h>

BIT_STATIC_ASSERT(BIT_N <= 1024 && BIT_L + BIT_K == 6, spectral_params_valid);

#define SPECTRAL_Q30 (INT64_C(1) << 30)
#define SPECTRAL_Q40 (UINT64_C(1) << 40)

static inline int32_t spectral_cos(unsigned index)
{
    index &= 2047U;
    if (index <= 512U)
        return bit_spectral_cos_q30[index];
    if (index <= 1024U)
        return -bit_spectral_cos_q30[1024U - index];
    if (index <= 1536U)
        return -bit_spectral_cos_q30[index - 1024U];
    return bit_spectral_cos_q30[2048U - index];
}

static uint32_t spectral_abs32(int32_t value)
{
    uint32_t mask = 0U - (uint32_t)(value < 0);
    return ((uint32_t)value ^ mask) - mask;
}

static void spectral_accumulate(uint64_t energy[BIT_N], int32_t re[BIT_N], int32_t im[BIT_N],
                                const poly *a, uint32_t error)
{
    for (unsigned j = 0; j < BIT_N; j++) {
        unsigned phase = j * (1024U / BIT_N);
        int32_t cosine = spectral_cos(phase);
        int32_t sine = -spectral_cos(2560U - phase);
        re[j] = (int32_t)((int64_t)a->coeffs[j] * cosine / 1024);
        im[j] = (int32_t)((int64_t)a->coeffs[j] * sine / 1024);
    }
    for (unsigned i = 1, j = 0; i < BIT_N; i++) {
        unsigned bit = BIT_N >> 1;
        for (; (j & bit) != 0; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            int32_t value = re[i];
            re[i] = re[j];
            re[j] = value;
            value = im[i];
            im[i] = im[j];
            im[j] = value;
        }
    }
    /* len = 2: phase = 0 -> (cos, sin) = (Q30, 0), exact identity twiddle (public loop). */
    for (unsigned i = 0; i < BIT_N; i += 2U) {
        int32_t ur = re[i], ui = im[i];
        int32_t vr = re[i + 1U], vi = im[i + 1U];
        re[i] = ur + vr;
        im[i] = ui + vi;
        re[i + 1U] = ur - vr;
        im[i + 1U] = ui - vi;
    }
    /* len = 4: j=0 -> (Q30, 0), j=1 -> phase=512 -> (0, -Q30) (exact, public loop). */
    for (unsigned i = 0; i < BIT_N; i += 4U) {
        int32_t ur0 = re[i], ui0 = im[i];
        int32_t vr0 = re[i + 2U], vi0 = im[i + 2U];
        re[i] = ur0 + vr0;
        im[i] = ui0 + vi0;
        re[i + 2U] = ur0 - vr0;
        im[i + 2U] = ui0 - vi0;

        int32_t ur1 = re[i + 1U], ui1 = im[i + 1U];
        int32_t vr1 = im[i + 3U], vi1 = -re[i + 3U];
        re[i + 1U] = ur1 + vr1;
        im[i + 1U] = ui1 + vi1;
        re[i + 3U] = ur1 - vr1;
        im[i + 3U] = ui1 - vi1;
    }
    /* len >= 8: hoist public twiddle (cosine, sine) outside i-loop; special-case public j=0 and j=len/4. */
    for (unsigned len = 8U, step = 256U; len <= BIT_N; len <<= 1, step >>= 1) {
        const unsigned half = len >> 1;
        const unsigned quarter = len >> 2;
        for (unsigned i = 0; i < BIT_N; i += len) {
            unsigned u = i, v = i + half;
            int32_t ur = re[u], ui = im[u];
            int32_t vr = re[v], vi = im[v];
            re[u] = ur + vr;
            im[u] = ui + vi;
            re[v] = ur - vr;
            im[v] = ui - vi;

            unsigned uq = i + quarter, vq = uq + half;
            int32_t urq = re[uq], uiq = im[uq];
            int32_t vrq = im[vq], viq = -re[vq];
            re[uq] = urq + vrq;
            im[uq] = uiq + viq;
            re[vq] = urq - vrq;
            im[vq] = uiq - viq;
        }
        for (unsigned j = 1U; j < half; j++) {
            if (j == quarter)
                continue;
            unsigned phase = j * step;
            int32_t cosine = spectral_cos(phase);
            int32_t sine = -spectral_cos(2560U - phase);
            for (unsigned i = 0; i < BIT_N; i += len) {
                unsigned u = i + j, v = u + half;
                int32_t rv = re[v], iv = im[v];
                int32_t vr =
                    (int32_t)(((int64_t)rv * cosine - (int64_t)iv * sine) / SPECTRAL_Q30);
                int32_t vi =
                    (int32_t)(((int64_t)rv * sine + (int64_t)iv * cosine) / SPECTRAL_Q30);
                int32_t ur = re[u], ui = im[u];
                re[u] = ur + vr;
                im[u] = ui + vi;
                re[v] = ur - vr;
                im[v] = ui - vi;
            }
        }
    }
    for (unsigned j = 0; j < BIT_N; j++) {
        uint32_t real = spectral_abs32(re[j]) + error;
        uint32_t imaginary = spectral_abs32(im[j]) + error;
        energy[j] += (uint64_t)real * real + (uint64_t)imaginary * imaginary;
    }
    bit_zeroize(re, BIT_N * sizeof(*re));
    bit_zeroize(im, BIT_N * sizeof(*im));
}

typedef struct {
    uint64_t energy[BIT_N];
    uint32_t top[BIT_N / BIT_TAU + 1];
    int32_t re[BIT_N];
    int32_t im[BIT_N];
} bit_spectral_ws;

uint64_t bit_keygen_spectral_bound_sq(const polyvecl *s_0, const polyveck *e)
{
    bit_spectral_ws *ws = (bit_spectral_ws *)malloc(sizeof(*ws));
    if (ws == NULL)
        return UINT64_MAX;
    uint64_t *energy = ws->energy;
    uint32_t *top = ws->top;
    uint64_t weighted = 0;
    uint32_t error = 2;

    for (unsigned j = 0; j < BIT_N; j++)
        energy[j] = 0;
    for (unsigned k = 0; k <= BIT_N / BIT_TAU; k++)
        top[k] = 0;

    for (unsigned len = 2; len <= BIT_N; len <<= 1)
        error += (3U * error + 1U) / 2U + 2U;

    for (unsigned i = 0; i < BIT_L; i++)
        spectral_accumulate(energy, ws->re, ws->im, &s_0->vec[i], error);
    for (unsigned i = 0; i < BIT_K; i++)
        spectral_accumulate(energy, ws->re, ws->im, &e->vec[i], error);

    /* SPECTRAL_Q40 is 2^40, so ceil(energy[j] / 2^40) <= 2^24 fits strictly in uint32_t,
     * allowing branchless 32-bit compare-exchange for Top-9 selection while keeping 64-bit weighting. */
    for (unsigned j = 0; j < BIT_N; j++) {
        uint32_t value =
            (uint32_t)((energy[j] >> 40) + ((energy[j] & (SPECTRAL_Q40 - 1)) != 0));
        for (unsigned k = 0; k <= BIT_N / BIT_TAU; k++) {
            uint32_t mask = bit_ct_mask32((unsigned)(top[k] < value));
            uint32_t swap = (value ^ top[k]) & mask;
            top[k] ^= swap;
            value ^= swap;
        }
    }
    for (unsigned k = 0; k < BIT_N / BIT_TAU; k++)
        weighted += (uint64_t)BIT_TAU * BIT_TAU * (uint64_t)top[k];
    weighted += (uint64_t)BIT_TAU * (BIT_N % BIT_TAU) * (uint64_t)top[BIT_N / BIT_TAU];

    /* BIT_N is a power of two (256/512/1024), so / BIT_N is an exact shift. */
    uint64_t bound = BIT_TAU + (weighted / BIT_N) + ((weighted & (BIT_N - 1U)) != 0);
    bit_zeroize(ws, sizeof(*ws));
    free(ws);
    return bound;
}

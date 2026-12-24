#include "pack.h"
#include "parameters.h"

static inline void pack4_q10(uint16_t a, uint16_t b, uint16_t c, uint16_t d, uint8_t out[5])
{
    uint32_t t0 = a & 0x03FFu;
    uint32_t t1 = b & 0x03FFu;
    uint32_t t2 = c & 0x03FFu;
    uint32_t t3 = d & 0x03FFu;

    out[0] = (uint8_t)t0;
    out[1] = (uint8_t)((t0 >> 8) | (t1 << 2));
    out[2] = (uint8_t)((t1 >> 6) | (t2 << 4));
    out[3] = (uint8_t)((t2 >> 4) | (t3 << 6));
    out[4] = (uint8_t)(t3 >> 2);
}

static inline void unpack4_q10(const uint8_t in[5], uint16_t out[4])
{
    uint32_t b0 = in[0];
    uint32_t b1 = in[1];
    uint32_t b2 = in[2];
    uint32_t b3 = in[3];
    uint32_t b4 = in[4];

    out[0] = (uint16_t)(b0 | ((b1 & 0x03u) << 8));
    out[1] = (uint16_t)((b1 >> 2) | ((b2 & 0x0Fu) << 6));
    out[2] = (uint16_t)((b2 >> 4) | ((b3 & 0x3Fu) << 4));
    out[3] = (uint16_t)((b3 >> 6) | (b4 << 2));
}

static void pack_q10_linear(const uint16_t *in, size_t count, uint8_t *out)
{
    for (size_t i = 0; i < count; i += 4u, out += 5u) {
        pack4_q10(in[i + 0u], in[i + 1u], in[i + 2u], in[i + 3u], out);
    }
}

void unpack_q10_linear(const uint8_t *in, size_t count, uint16_t *out)
{
    for (size_t i = 0; i < count; i += 4u, in += 5u) {
        unpack4_q10(in, out + i);
    }
}

void pack_sk(const uint16_t *S, uint8_t *sk)
{
    const size_t count = (size_t)SCLOUDPLUS_N * SCLOUDPLUS_NBAR;
    for (size_t i = 0; i < count; i += 4u) {
        uint8_t s0 = (uint8_t)(S[i + 0u] & 0x03u);
        uint8_t s1 = (uint8_t)(S[i + 1u] & 0x03u);
        uint8_t s2 = (uint8_t)(S[i + 2u] & 0x03u);
        uint8_t s3 = (uint8_t)(S[i + 3u] & 0x03u);
        sk[i >> 2] = (uint8_t)(s0 | (s1 << 2) | (s2 << 4) | (s3 << 6));
    }
}

static inline uint16_t unpack_sk_coeff(uint8_t v)
{
    uint16_t x = (uint16_t)(v & 0x03u);
    uint16_t sign = (uint16_t)(x >> 1);
    uint16_t sign_mask = (uint16_t)(0u - sign);
    return (uint16_t)(x | (sign_mask & 0xFFFCu));
}

void unpack_sk(const uint8_t *sk, uint16_t *S)
{
    const size_t count = (size_t)SCLOUDPLUS_N * SCLOUDPLUS_NBAR;
    for (size_t i = 0; i < count; i += 4u) {
        uint8_t packed = sk[i >> 2];
        S[i + 0u] = unpack_sk_coeff(packed);
        S[i + 1u] = unpack_sk_coeff((uint8_t)(packed >> 2));
        S[i + 2u] = unpack_sk_coeff((uint8_t)(packed >> 4));
        S[i + 3u] = unpack_sk_coeff((uint8_t)(packed >> 6));
    }
}

void pack_pk(const uint16_t *B, uint8_t *pk)
{
    pack_q10_linear(B, (size_t)SCLOUDPLUS_M * SCLOUDPLUS_NBAR, pk);
}

void unpack_pk(const uint8_t *pk, uint16_t *B)
{
    unpack_q10_linear(pk, (size_t)SCLOUDPLUS_M * SCLOUDPLUS_NBAR, B);
}

void pack_c1(const uint16_t *C, uint8_t *out)
{
    pack_q10_linear(C, (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_N, out);
}

void unpack_c1(const uint8_t *in, uint16_t *C)
{
    unpack_q10_linear(in, (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_N, C);
}

void pack_c2(const uint16_t *C, uint8_t *out)
{
    pack_q10_linear(C, (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_NBAR, out);
}

void unpack_c2(const uint8_t *in, uint16_t *C)
{
    unpack_q10_linear(in, (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_NBAR, C);
}

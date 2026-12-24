/********************************************************************************************
* FrodoKEM: Learning with Errors Key Encapsulation
*
* Abstract: additional functions for FrodoKEM (specialized 15/16-bit pack/unpack & CT verify)
*********************************************************************************************/

#include "memops.h"
#include "frodo_macrify.h"

#define min(x, y) (((x) < (y)) ? (x) : (y))

static inline void pack15_8(unsigned char *out, const uint16_t *in)
{
    uint32_t v0 = in[0] & 0x7FFFU;
    uint32_t v1 = in[1] & 0x7FFFU;
    uint32_t v2 = in[2] & 0x7FFFU;
    uint32_t v3 = in[3] & 0x7FFFU;
    uint32_t v4 = in[4] & 0x7FFFU;
    uint32_t v5 = in[5] & 0x7FFFU;
    uint32_t v6 = in[6] & 0x7FFFU;
    uint32_t v7 = in[7] & 0x7FFFU;

    out[0]  = (unsigned char)(v0 >> 7);
    out[1]  = (unsigned char)(((v0 & 0x7FU) << 1) | (v1 >> 14));
    out[2]  = (unsigned char)(v1 >> 6);
    out[3]  = (unsigned char)(((v1 & 0x3FU) << 2) | (v2 >> 13));
    out[4]  = (unsigned char)(v2 >> 5);
    out[5]  = (unsigned char)(((v2 & 0x1FU) << 3) | (v3 >> 12));
    out[6]  = (unsigned char)(v3 >> 4);
    out[7]  = (unsigned char)(((v3 & 0x0FU) << 4) | (v4 >> 11));
    out[8]  = (unsigned char)(v4 >> 3);
    out[9]  = (unsigned char)(((v4 & 0x07U) << 5) | (v5 >> 10));
    out[10] = (unsigned char)(v5 >> 2);
    out[11] = (unsigned char)(((v5 & 0x03U) << 6) | (v6 >> 9));
    out[12] = (unsigned char)(v6 >> 1);
    out[13] = (unsigned char)(((v6 & 0x01U) << 7) | (v7 >> 8));
    out[14] = (unsigned char)v7;
}

static inline void unpack15_8(uint16_t *out, const unsigned char *in)
{
    uint32_t b0  = in[0],  b1  = in[1],  b2  = in[2],  b3  = in[3];
    uint32_t b4  = in[4],  b5  = in[5],  b6  = in[6],  b7  = in[7];
    uint32_t b8  = in[8],  b9  = in[9],  b10 = in[10], b11 = in[11];
    uint32_t b12 = in[12], b13 = in[13], b14 = in[14];

    out[0] = (uint16_t)((b0 << 7) | (b1 >> 1));
    out[1] = (uint16_t)(((b1 & 0x01U) << 14) | (b2 << 6) | (b3 >> 2));
    out[2] = (uint16_t)(((b3 & 0x03U) << 13) | (b4 << 5) | (b5 >> 3));
    out[3] = (uint16_t)(((b5 & 0x07U) << 12) | (b6 << 4) | (b7 >> 4));
    out[4] = (uint16_t)(((b7 & 0x0FU) << 11) | (b8 << 3) | (b9 >> 5));
    out[5] = (uint16_t)(((b9 & 0x1FU) << 10) | (b10 << 2) | (b11 >> 6));
    out[6] = (uint16_t)(((b11 & 0x3FU) << 9) | (b12 << 1) | (b13 >> 7));
    out[7] = (uint16_t)(((b13 & 0x7FU) << 8) | b14);
}

void frodo_pack(unsigned char *out, const size_t outlen, const uint16_t *in, const size_t inlen, const unsigned char lsb)
{ // Pack the input uint16 vector into a char output vector, copying lsb bits from each input element.
    if (lsb == 16 && (inlen * 2U) == outlen) {
        size_t i = 0;
        for (; i + 4U <= inlen; i += 4U, out += 8) {
            uint32_t v0 = in[i + 0U], v1 = in[i + 1U], v2 = in[i + 2U], v3 = in[i + 3U];
            out[0] = (unsigned char)(v0 >> 8); out[1] = (unsigned char)v0;
            out[2] = (unsigned char)(v1 >> 8); out[3] = (unsigned char)v1;
            out[4] = (unsigned char)(v2 >> 8); out[5] = (unsigned char)v2;
            out[6] = (unsigned char)(v3 >> 8); out[7] = (unsigned char)v3;
        }
        for (; i < inlen; ++i, out += 2) {
            uint32_t v = in[i];
            out[0] = (unsigned char)(v >> 8);
            out[1] = (unsigned char)v;
        }
        return;
    }

    if (lsb == 15 && ((inlen & 7U) == 0U) && ((inlen / 8U) * 15U == outlen)) {
        for (size_t i = 0; i < inlen; i += 8U, out += 15) {
            pack15_8(out, in + i);
        }
        return;
    }

    memset(out, 0, outlen);

    size_t i = 0;
    size_t j = 0;
    uint16_t w = 0;
    unsigned char bits = 0;

    while (i < outlen && (j < inlen || ((j == inlen) && (bits > 0)))) {
        unsigned char b = 0;
        while (b < 8) {
            int nbits = min(8 - b, bits);
            uint16_t mask = (uint16_t)((1U << nbits) - 1U);
            unsigned char t = (unsigned char)((w >> (bits - nbits)) & mask);
            out[i] = (unsigned char)(out[i] + (t << (8 - b - nbits)));
            b = (unsigned char)(b + nbits);
            bits = (unsigned char)(bits - nbits);
            w &= (uint16_t)~(mask << bits);

            if (bits == 0) {
                if (j < inlen) {
                    w = in[j];
                    bits = lsb;
                    j++;
                } else {
                    break;
                }
            }
        }
        if (b == 8) {
            i++;
        }
    }
}

void frodo_unpack(uint16_t *out, const size_t outlen, const unsigned char *in, const size_t inlen, const unsigned char lsb)
{ // Unpack the input char vector into a uint16_t output vector, copying lsb bits
    if (lsb == 16 && (outlen * 2U) == inlen) {
        size_t i = 0;
        for (; i + 4U <= outlen; i += 4U, in += 8) {
            out[i + 0U] = (uint16_t)(((uint32_t)in[0] << 8) | in[1]);
            out[i + 1U] = (uint16_t)(((uint32_t)in[2] << 8) | in[3]);
            out[i + 2U] = (uint16_t)(((uint32_t)in[4] << 8) | in[5]);
            out[i + 3U] = (uint16_t)(((uint32_t)in[6] << 8) | in[7]);
        }
        for (; i < outlen; ++i, in += 2) {
            out[i] = (uint16_t)(((uint32_t)in[0] << 8) | in[1]);
        }
        return;
    }

    if (lsb == 15 && ((outlen & 7U) == 0U) && ((outlen / 8U) * 15U == inlen)) {
        for (size_t i = 0; i < outlen; i += 8U, in += 15) {
            unpack15_8(out + i, in);
        }
        return;
    }

    memset(out, 0, outlen * sizeof(uint16_t));

    size_t i = 0;
    size_t j = 0;
    unsigned char w = 0;
    unsigned char bits = 0;

    while (i < outlen && (j < inlen || ((j == inlen) && (bits > 0)))) {
        unsigned char b = 0;
        while (b < lsb) {
            int nbits = min(lsb - b, bits);
            uint16_t mask = (uint16_t)((1U << nbits) - 1U);
            unsigned char t = (unsigned char)((w >> (bits - nbits)) & mask);
            out[i] = (uint16_t)(out[i] + (t << (lsb - b - nbits)));
            b = (unsigned char)(b + nbits);
            bits = (unsigned char)(bits - nbits);
            w &= (unsigned char)~(mask << bits);

            if (bits == 0) {
                if (j < inlen) {
                    w = in[j];
                    bits = 8;
                    j++;
                } else {
                    break;
                }
            }
        }
        if (b == lsb) {
            i++;
        }
    }
}

int8_t ct_verify(const uint16_t *a, const uint16_t *b, size_t len)
{ // Compare two arrays in constant time. Returns 0 if equal, -1 otherwise.
    uint16_t r = 0;

    for (size_t i = 0; i < len; i++) {
        r |= (uint16_t)(a[i] ^ b[i]);
    }

    r = (uint16_t)((-(int16_t)(r >> 1) | -(int16_t)(r & 1)) >> (8 * sizeof(uint16_t) - 1));
    return (int8_t)r;
}

int8_t ct_verify_packed(const uint16_t *b, const uint8_t *packed, size_t nelem, unsigned int logq)
{ // Constant-time compare of pack(b) against already-packed bytes. Returns 0 if equal, -1 otherwise.
    uint32_t r = 0;

    if (logq == 16U) {
        const uint8_t *p = packed;
        for (size_t k = 0; k < nelem; k++, p += 2) {
            uint32_t pv = ((uint32_t)p[0] << 8) | p[1];
            r |= pv ^ (uint32_t)b[k];
        }
    } else if (logq == 15U && (nelem & 7U) == 0U) {
        const uint8_t *p = packed;
        for (size_t k = 0; k < nelem; k += 8U, p += 15) {
            uint32_t v0 = b[k + 0U] & 0x7FFFU;
            uint32_t v1 = b[k + 1U] & 0x7FFFU;
            uint32_t v2 = b[k + 2U] & 0x7FFFU;
            uint32_t v3 = b[k + 3U] & 0x7FFFU;
            uint32_t v4 = b[k + 4U] & 0x7FFFU;
            uint32_t v5 = b[k + 5U] & 0x7FFFU;
            uint32_t v6 = b[k + 6U] & 0x7FFFU;
            uint32_t v7 = b[k + 7U] & 0x7FFFU;

            r |= (uint32_t)((unsigned char)(v0 >> 7) ^ p[0]);
            r |= (uint32_t)((unsigned char)(((v0 & 0x7FU) << 1) | (v1 >> 14)) ^ p[1]);
            r |= (uint32_t)((unsigned char)(v1 >> 6) ^ p[2]);
            r |= (uint32_t)((unsigned char)(((v1 & 0x3FU) << 2) | (v2 >> 13)) ^ p[3]);
            r |= (uint32_t)((unsigned char)(v2 >> 5) ^ p[4]);
            r |= (uint32_t)((unsigned char)(((v2 & 0x1FU) << 3) | (v3 >> 12)) ^ p[5]);
            r |= (uint32_t)((unsigned char)(v3 >> 4) ^ p[6]);
            r |= (uint32_t)((unsigned char)(((v3 & 0x0FU) << 4) | (v4 >> 11)) ^ p[7]);
            r |= (uint32_t)((unsigned char)(v4 >> 3) ^ p[8]);
            r |= (uint32_t)((unsigned char)(((v4 & 0x07U) << 5) | (v5 >> 10)) ^ p[9]);
            r |= (uint32_t)((unsigned char)(v5 >> 2) ^ p[10]);
            r |= (uint32_t)((unsigned char)(((v5 & 0x03U) << 6) | (v6 >> 9)) ^ p[11]);
            r |= (uint32_t)((unsigned char)(v6 >> 1) ^ p[12]);
            r |= (uint32_t)((unsigned char)(((v6 & 0x01U) << 7) | (v7 >> 8)) ^ p[13]);
            r |= (uint32_t)((unsigned char)v7 ^ p[14]);
        }
    } else {
        uint8_t tmp[16];
        for (size_t k = 0; k < nelem; k += 8U) {
            frodo_pack(tmp, logq, &b[k], 8, (unsigned char)logq);
            const uint8_t *slice = packed + (k / 8U) * logq;
            for (unsigned int t = 0; t < logq; t++) {
                r |= (uint32_t)(tmp[t] ^ slice[t]);
            }
        }
    }

    r = (uint32_t)(-(int32_t)(r != 0U));
    return (int8_t)r;
}

void ct_select(uint8_t *r, const uint8_t *a, const uint8_t *b, size_t len, int8_t selector)
{ // Select one of the two input arrays to be moved to r
  // If (selector == 0) then load r with a, else if (selector == -1) load r with b
    for (size_t i = 0; i < len; i++) {
        r[i] = (uint8_t)((~selector & a[i]) | (selector & b[i]));
    }
}

void clear_bytes(uint8_t *mem, size_t n)
{ // Constant-time zeroize with 32-bit word fast path.
    volatile uint8_t *v = mem;
    while (n > 0U && (((uintptr_t)v & 3U) != 0U)) {
        *v++ = 0;
        n--;
    }
    volatile uint32_t *vw = (volatile uint32_t *)v;
    while (n >= 16U) {
        vw[0] = 0; vw[1] = 0; vw[2] = 0; vw[3] = 0;
        vw += 4;
        n -= 16U;
    }
    while (n >= 4U) {
        *vw++ = 0;
        n -= 4U;
    }
    v = (volatile uint8_t *)vw;
    while (n--) {
        *v++ = 0;
    }
}

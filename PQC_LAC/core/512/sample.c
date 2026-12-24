/*
Copyright (c) 2026 Yu Zhang.
Organization: State Key Laboratory of Cyberspace Security Defense,Institute of Information Engineering, CAS
              School of Cyber Security, University of Chinese Academy of Sciences
File Description: Implements polynomial sampling routines for the reference POLARLAC-512 instance.
*/

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "params.h"
#include "ntt.h"
#include "symmetric.h"
#include "poly.h"
#include "sample.h"


#define GEN_A_Q5_BYTES 1368
#define GEN_A_Q4_BYTES 30

static inline unsigned int rejection_uniformQ5_u48(uint64_t *r, uint32_t len, const uint8_t *buf, uint32_t buflen)
{
    unsigned int i, j;
    uint64_t x;

    const uint64_t Q5 = 268925323054849ULL; /* 769^5 */

    i = j = 0;

    while(i < len && (j + 6) <= buflen)
    {
        x =  (uint64_t)buf[j + 0]
          | ((uint64_t)buf[j + 1] << 8)
          | ((uint64_t)buf[j + 2] << 16)
          | ((uint64_t)buf[j + 3] << 24)
          | ((uint64_t)buf[j + 4] << 32)
          | ((uint64_t)buf[j + 5] << 40);

        j += 6;

        if(x < Q5)
            r[i++] = x;
    }

    return i;
}

static inline unsigned int rejection_uniformQ4_u39(uint64_t *r, uint32_t len, const uint8_t *buf, uint32_t buflen)
{
    unsigned int i, j;
    uint64_t x;

    const uint64_t Q4 = 349707832321ULL; /* 769^4 */

    i = j = 0;

    while(i < len && (j + 5) <= buflen)
    {
        x =  (uint64_t)buf[j + 0]
          | ((uint64_t)buf[j + 1] << 8)
          | ((uint64_t)buf[j + 2] << 16)
          | ((uint64_t)buf[j + 3] << 24)
          | (((uint64_t)buf[j + 4] & 0x7FULL) << 32);

        j += 5;

        if(x < Q4)
            r[i++] = x;
    }

    return i;
}

static inline int sample_uniformQ_coeffs(int16_t *a, xof128_stream *stream)
{
    unsigned int t;
    uint8_t buf5[GEN_A_Q5_BYTES];
    uint8_t buf4[GEN_A_Q4_BYTES];
    uint64_t tmp[205];

    t = 0;
    while(t < 204)
    {
        if (bit_xof128_stream_squeeze(stream, buf5, GEN_A_Q5_BYTES) != 0) {
            return -1;
        }
        t += rejection_uniformQ5_u48(tmp + t, 204 - t, buf5, GEN_A_Q5_BYTES);
    }

    t = 0;
    while(t < 1)
    {
        if (bit_xof128_stream_squeeze(stream, buf4, GEN_A_Q4_BYTES) != 0) {
            return -1;
        }
        t += rejection_uniformQ4_u39(tmp + 204, 1, buf4, GEN_A_Q4_BYTES);
    }

    for (unsigned group = 0; group < 204; group++) {
        uint64_t x = tmp[group];
        for (unsigned j = 0; j < 5; j++) {
            *a++ = (int16_t)(x % RL_KEM_Q);
            x /= RL_KEM_Q;
        }
    }
    uint64_t tail = tmp[204];
    for (unsigned j = 0; j < 4; j++) {
        *a++ = (int16_t)(tail % RL_KEM_Q);
        tail /= RL_KEM_Q;
    }
    return 0;
}

int poly_generate_uniformQ(polarlac_polymat *a, const uint8_t *seed, int transposed)
{
    unsigned int i, j;
    uint8_t exseed[PK_SEED_LEN_BYTES + 2];
    xof128_stream stream;

    memcpy(exseed, seed, PK_SEED_LEN_BYTES);

    for(i = 0; i < RL_KEM_K; i++)
    {
        for(j = 0; j < RL_KEM_K; j++)
        {
            if(transposed)
            {
                exseed[PK_SEED_LEN_BYTES]     = i;
                exseed[PK_SEED_LEN_BYTES + 1] = j;
            }
            else
            {
                exseed[PK_SEED_LEN_BYTES]     = j;
                exseed[PK_SEED_LEN_BYTES + 1] = i;
            }

            bit_xof128_stream_init(&stream, exseed, PK_SEED_LEN_BYTES + 2, 0);

            int rc = sample_uniformQ_coeffs(a->row[i].vec[j].coeffs, &stream);
            bit_xof128_stream_release(&stream);
            if (rc != 0) return rc;

        }
    }
    return 0;
}

void poly_decode_tenary_bytes(int16_t *a, const uint8_t *buf)
{
    /* Even and odd bits encode two independent (AND - AND) coefficients. */
    for (unsigned j = 0; j < RL_KEM_N / 2; j++) {
        unsigned x = buf[j];
        unsigned pos = x & (x >> 2), neg = pos >> 4;
        a[j] = (int)(pos & 1) - (int)(neg & 1);
        a[j + RL_KEM_N / 2] = (int)((pos >> 1) & 1) - (int)((neg >> 1) & 1);
    }
}

int poly_generate_tenary(int16_t *a, const uint8_t *seed, uint8_t nonce)
{
    uint8_t buf[POLARLAC_TERNARY_XOF_BYTES];
    xof128_stream stream;

    bit_xof128_stream_init(&stream, seed, KEM_SEED_LEN_BYTES, nonce);
    int rc = bit_xof128_stream_squeeze(&stream, buf, sizeof(buf));
    bit_xof128_stream_release(&stream);
    if (rc != 0) return rc;
    poly_decode_tenary_bytes(a, buf);
    return 0;
}

int sample_polyvec_pair(polarlac_polyvec *first, polarlac_polyvec *second,
                         const uint8_t *seed, uint8_t *nonce)
{
    uint8_t n = *nonce;
    for (int k = 0; k < RL_KEM_K; k++) {
        if (poly_generate_tenary(first->vec[k].coeffs, seed, n++) != 0) return -1;
    }
    for (int k = 0; k < RL_KEM_K; k++) {
        if (poly_generate_tenary(second->vec[k].coeffs, seed, n++) != 0) return -1;
    }
    *nonce = n;
    return 0;
}

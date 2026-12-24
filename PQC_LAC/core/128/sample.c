/*
Copyright (c) 2026 Yu Zhang.
Organization: State Key Laboratory of Cyberspace Security Defense,Institute of Information Engineering, CAS
              School of Cyber Security, University of Chinese Academy of Sciences
File Description: Implements polynomial sampling routines for the reference POLARLAC-128 instance.
*/

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "params.h"
#include "ntt.h"
#include "symmetric.h"
#include "poly.h"
#include "sample.h"

int poly_generate_uniformQ(polarlac_polymat *a, const uint8_t *seed, int transposed)
{
    unsigned int i, j, t;
    uint8_t buf[RL_KEM_N], exseed[PK_SEED_LEN_BYTES+2];
    xof128_stream stream;
    memcpy(exseed, seed, PK_SEED_LEN_BYTES);

    for(i = 0; i < RL_KEM_K; i++)
    {
        for(j = 0; j < RL_KEM_K; j++)
        {

            if(transposed)
            {
                exseed[PK_SEED_LEN_BYTES] = i;
                exseed[PK_SEED_LEN_BYTES+1] = j;
            }
            else
            {
                exseed[PK_SEED_LEN_BYTES] = j;
                exseed[PK_SEED_LEN_BYTES+1] = i;
            }
            bit_xof128_stream_init(&stream, exseed, PK_SEED_LEN_BYTES+2, 0);
            int rc = bit_xof128_stream_squeeze(&stream, buf, RL_KEM_N);
            bit_xof128_stream_release(&stream);
            if (rc != 0) return rc;
            for(t = 0; t < RL_KEM_N; t++)
            {
                a->row[i].vec[j].coeffs[t] = (int16_t)buf[t];
            }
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

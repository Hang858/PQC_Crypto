/* Unified NTT storage F, format version 2. Pure C coordinate definitions.
 * c is a coordinate in the original scalar (C) order; the returned index is F.
 * No secret-dependent indexing: every caller derives c from public loop indices.
 */
#ifndef POLARLAC_NTT_STORAGE_H
#define POLARLAC_NTT_STORAGE_H
#include "params.h"
#define POLARLAC_FORMAT_VERSION 2
#define POLARLAC_NTT_BLOCK (RL_KEM_N / 128)
#if RL_KEM_N < 1024
#define POLARLAC_NTT_TILE 128
#define POLARLAC_F_COEFF_OFFSET(j) (16*(j))
#else
#define POLARLAC_NTT_TILE 256
#define POLARLAC_F_COEFF_OFFSET(j) (16*((j)&3)+32*((j)&4))
#endif
static inline unsigned polarlac_f_index(unsigned c)
{
#if RL_KEM_N < 1024
    return (c & ~127U) + 16U*(c & 7U) + ((c & 127U) >> 3);
#else
    unsigned row = (c & 255U) >> 4;
    unsigned col = c & 15U;
    unsigned group = (col & 3U) + ((col & 8U) >> 1) + ((col & 4U) << 1);
    unsigned lane = 2U*(row & 7U) + (row >> 3);
    return (c & ~255U) + 16U*group + lane;
#endif
}
static inline unsigned polarlac_c_index(unsigned i)
{
#if RL_KEM_N < 1024
    return (i & ~127U) + 8U*(i & 15U) + ((i & 127U) >> 4);
#else
    unsigned group = (i & 255U) >> 4;
    unsigned col = (group & 3U) + ((group & 4U) << 1) + ((group & 8U) >> 1);
    unsigned row = (i & 15U)/2 + 8U*(i & 1U);
    return (i & ~255U) + 16U*row + col;
#endif
}
#endif

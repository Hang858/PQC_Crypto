#include "sample.h"
#include "fips202.h"
#include "parameters.h"
#include "malloc.h"
#include "util.h"
#include "operator_interface.h"
#include <string.h>

#define SAMPLE_SHAKE_BLOCKS 4u
#define SAMPLE_BUF_MAX      (SHAKE128_RATE * SAMPLE_SHAKE_BLOCKS)
#define SAMPLE_BD6_BATCH    96u
#define SAMPLE_REJECT_CAP   256u

typedef struct {
    scloudplus_xof_state state;
    uint8_t alg;
    uint16_t block_size;
    uint16_t block_pos;
    uint16_t block_len;
    uint8_t block[SAMPLE_BUF_MAX];
} sample_reader;

typedef struct {
    sample_reader reader;
    uint8_t bits[SAMPLE_REJECT_CAP];
    uint16_t bit_pos;
    uint16_t bit_len;
} sample_reject_reader;

static void reader_refill(sample_reader *r)
{
    r->block_len = r->block_size;
    scloudplus_shake_squeeze(&r->state, r->alg, r->block, r->block_len);
    r->block_pos = 0u;
}

static void reader_init(sample_reader *r, const uint8_t *seed, size_t seedlen)
{
    memset(r, 0, sizeof(*r));
    if (SCLOUDPLUS_SAMPLE_SHAKE256) {
        r->alg = OP_ALG_SHAKE256;
        r->block_size = (uint16_t)(SHAKE256_RATE * SAMPLE_SHAKE_BLOCKS);
    } else {
        r->alg = OP_ALG_SHAKE128;
        r->block_size = (uint16_t)(SHAKE128_RATE * SAMPLE_SHAKE_BLOCKS);
    }
    scloudplus_shake_init(&r->state, r->alg);
    scloudplus_shake_absorb(&r->state, r->alg, seed, seedlen);
    reader_refill(r);
}

static inline uint8_t reader_byte(sample_reader *r)
{
    if (r->block_pos == r->block_len) {
        reader_refill(r);
    }
    return r->block[r->block_pos++];
}

static inline uint16_t ct_is_zero_u32(uint32_t value)
{
    return (uint16_t)((((value | (0u - value)) >> 31) ^ 1u) & 1u);
}

static inline uint8_t sample_accept_lt_u32(uint32_t candidate, uint32_t limit)
{
    return (uint8_t)((candidate - limit) >> 31);
}

static inline uint16_t bd2_coeff_from_pair(uint8_t pair)
{
    uint16_t lhs = (uint16_t)((pair >> 1) & 1u);
    uint16_t rhs = (uint16_t)(pair & 1u);
    return (uint16_t)(lhs - rhs);
}

static void sample_bd2_from_reader(sample_reader *r, size_t coeffs, uint16_t *out)
{
    size_t i = 0u;
    while (i < coeffs) {
        if (r->block_pos == r->block_len) {
            reader_refill(r);
        }
        size_t avail_bytes = (size_t)(r->block_len - r->block_pos);
        size_t need_bytes = (coeffs - i) >> 2;
        size_t take = (avail_bytes < need_bytes) ? avail_bytes : need_bytes;
        const uint8_t *p = r->block + r->block_pos;
        r->block_pos = (uint16_t)(r->block_pos + take);
        for (size_t b = 0u; b < take; b++, i += 4u) {
            uint8_t byte = p[b];
            out[i + 0u] = bd2_coeff_from_pair((uint8_t)(byte & 0x03u));
            out[i + 1u] = bd2_coeff_from_pair((uint8_t)((byte >> 2) & 0x03u));
            out[i + 2u] = bd2_coeff_from_pair((uint8_t)((byte >> 4) & 0x03u));
            out[i + 3u] = bd2_coeff_from_pair((uint8_t)(byte >> 6));
        }
    }
}

static inline uint16_t bd4_coeff_from_nibble(uint8_t nibble)
{
    uint16_t lhs = ct_is_zero_u32((uint32_t)(nibble & 0x03u));
    uint16_t rhs = ct_is_zero_u32((uint32_t)((nibble >> 2) & 0x03u));
    return (uint16_t)(lhs - rhs);
}

static void sample_bd4_from_reader(sample_reader *r, size_t coeffs, uint16_t *out)
{
    size_t i = 0u;
    while (i < coeffs) {
        if (r->block_pos == r->block_len) {
            reader_refill(r);
        }
        size_t avail_bytes = (size_t)(r->block_len - r->block_pos);
        size_t need_bytes = (coeffs - i) >> 1;
        size_t take = (avail_bytes < need_bytes) ? avail_bytes : need_bytes;
        const uint8_t *p = r->block + r->block_pos;
        r->block_pos = (uint16_t)(r->block_pos + take);
        for (size_t b = 0u; b < take; b++, i += 2u) {
            uint8_t byte = p[b];
            out[i + 0u] = bd4_coeff_from_nibble((uint8_t)(byte & 0x0Fu));
            out[i + 1u] = bd4_coeff_from_nibble((uint8_t)(byte >> 4));
        }
    }
}

static void sample_bd6_refill(sample_reject_reader *rr)
{
    uint8_t tmp[SAMPLE_BD6_BATCH];
    do {
        const uint8_t *bytes;
        if ((size_t)(rr->reader.block_len - rr->reader.block_pos) >= SAMPLE_BD6_BATCH) {
            bytes = rr->reader.block + rr->reader.block_pos;
            rr->reader.block_pos = (uint16_t)(rr->reader.block_pos + SAMPLE_BD6_BATCH);
        } else {
            for (size_t i = 0u; i < SAMPLE_BD6_BATCH; i++) {
                tmp[i] = reader_byte(&rr->reader);
            }
            bytes = tmp;
        }
        uint16_t count = 0u;
        for (size_t i = 0u; i < SAMPLE_BD6_BATCH; i += 3u) {
            uint32_t chunk = (uint32_t)bytes[i + 0u] |
                             ((uint32_t)bytes[i + 1u] << 8) |
                             ((uint32_t)bytes[i + 2u] << 16);
            for (unsigned int lane = 0u; lane < 8u; lane++) {
                uint32_t cand = (chunk >> (3u * lane)) & 0x07u;
                rr->bits[count] = (uint8_t)ct_is_zero_u32(cand);
                count = (uint16_t)(count + sample_accept_lt_u32(cand, 6u));
            }
        }
        rr->bit_len = count;
        rr->bit_pos = 0u;
    } while (rr->bit_len == 0u);
    scloudplus_secure_zeroize(tmp, sizeof(tmp));
}

static inline uint8_t sample_bd6_next_bit(sample_reject_reader *rr)
{
    if (rr->bit_pos == rr->bit_len) {
        sample_bd6_refill(rr);
    }
    return rr->bits[rr->bit_pos++];
}

static void sample_bd6_from_reader(sample_reject_reader *rr, size_t coeffs, uint16_t *out)
{
    for (size_t i = 0u; i < coeffs; i++) {
        uint8_t lhs = sample_bd6_next_bit(rr);
        uint8_t rhs = sample_bd6_next_bit(rr);
        out[i] = (uint16_t)((int)lhs - (int)rhs);
    }
}

static int sample_bd_single(uint16_t bd, const uint8_t *seed, size_t seedlen,
                            size_t coeffs, uint16_t *out)
{
    if (bd == 6u) {
        sample_reject_reader *rr = (sample_reject_reader *)malloc(sizeof(*rr));
        if (rr == NULL) {
            return -1;
        }
        reader_init(&rr->reader, seed, seedlen);
        rr->bit_pos = 0u;
        rr->bit_len = 0u;
        sample_bd6_from_reader(rr, coeffs, out);
        scloudplus_secure_zeroize(rr, sizeof(*rr));
        free(rr);
        return 0;
    }

    sample_reader *r = (sample_reader *)malloc(sizeof(*r));
    if (r == NULL) {
        return -1;
    }
    reader_init(r, seed, seedlen);
    if (bd == 2u) {
        sample_bd2_from_reader(r, coeffs, out);
    } else {
        sample_bd4_from_reader(r, coeffs, out);
    }
    scloudplus_secure_zeroize(r, sizeof(*r));
    free(r);
    return 0;
}

int sample_s(const uint8_t *seed, size_t seedlen, uint16_t *s)
{
    return sample_bd_single(SCLOUDPLUS_SECRET_BD, seed, seedlen,
                            (size_t)SCLOUDPLUS_N * SCLOUDPLUS_NBAR, s);
}

int sample_sp(const uint8_t *seed, size_t seedlen, uint16_t *sp)
{
    return sample_bd_single(SCLOUDPLUS_SECRET_BD, seed, seedlen,
                            (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_M, sp);
}

int sample_e(const uint8_t *seed, size_t seedlen, uint16_t *e)
{
    return sample_bd_single(SCLOUDPLUS_ERROR_BD, seed, seedlen,
                            (size_t)SCLOUDPLUS_M * SCLOUDPLUS_NBAR, e);
}

int sample_e12(const uint8_t *seed, size_t seedlen, uint16_t *e1, uint16_t *e2)
{
    const size_t n1 = (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_N;
    const size_t n2 = (size_t)SCLOUDPLUS_MBAR * SCLOUDPLUS_NBAR;

    if (SCLOUDPLUS_ERROR_BD == 6u) {
        sample_reject_reader *rr = (sample_reject_reader *)malloc(sizeof(*rr));
        if (rr == NULL) {
            return -1;
        }
        reader_init(&rr->reader, seed, seedlen);
        rr->bit_pos = 0u;
        rr->bit_len = 0u;
        sample_bd6_from_reader(rr, n1, e1);
        sample_bd6_from_reader(rr, n2, e2);
        scloudplus_secure_zeroize(rr, sizeof(*rr));
        free(rr);
        return 0;
    }

    sample_reader *r = (sample_reader *)malloc(sizeof(*r));
    if (r == NULL) {
        return -1;
    }
    reader_init(r, seed, seedlen);
    sample_bd2_from_reader(r, n1, e1);
    sample_bd2_from_reader(r, n2, e2);
    scloudplus_secure_zeroize(r, sizeof(*r));
    free(r);
    return 0;
}

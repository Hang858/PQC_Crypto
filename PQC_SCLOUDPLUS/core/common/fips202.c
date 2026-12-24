#include "fips202.h"
#include "parameters.h"
#include "util.h"
#include "operator_interface.h"

#define SCLOUDPLUS_HASH_LABEL_F 0x46u
#define SCLOUDPLUS_HASH_LABEL_G 0x47u
#define SCLOUDPLUS_HASH_LABEL_H 0x48u
#define SCLOUDPLUS_HASH_LABEL_K 0x4Bu

void scloudplus_shake_init(scloudplus_xof_state *st, uint8_t alg)
{
    (void)OP_hash_init(alg, st->s, (int)sizeof(st->s));
}

void scloudplus_shake_absorb(scloudplus_xof_state *st, uint8_t alg, const uint8_t *in, size_t inlen)
{
    if (inlen > 0u) {
        (void)OP_hash_absorb(alg, st->s, (int)sizeof(st->s), in, (int)inlen);
    }
}

void scloudplus_shake_squeeze(scloudplus_xof_state *st, uint8_t alg, uint8_t *out, size_t outlen)
{
    if (outlen > 0u) {
        (void)OP_hash_squeeze(alg, st->s, (int)sizeof(st->s), out, (int)outlen);
    }
}

void shake128(uint8_t *out, size_t outlen, const uint8_t *in, size_t inlen)
{
    (void)OP_hash(OP_ALG_SHAKE128, out, (int)outlen, in, (int)inlen);
}

void shake256(uint8_t *out, size_t outlen, const uint8_t *in, size_t inlen)
{
    (void)OP_hash(OP_ALG_SHAKE256, out, (int)outlen, in, (int)inlen);
}

static void labeled_hash_1(uint8_t alg, uint8_t label,
                           uint8_t *out, size_t outlen,
                           const uint8_t *in, size_t inlen)
{
    scloudplus_xof_state st;
    (void)OP_hash_init(alg, st.s, (int)sizeof(st.s));
    (void)OP_hash_absorb(alg, st.s, (int)sizeof(st.s), &label, 1);
    if (inlen > 0u) {
        (void)OP_hash_absorb(alg, st.s, (int)sizeof(st.s), in, (int)inlen);
    }
    (void)OP_hash_squeeze(alg, st.s, (int)sizeof(st.s), out, (int)outlen);
    scloudplus_secure_zeroize(&st, sizeof(st));
}

void scloudplus_F(uint8_t *output, size_t outlen, const uint8_t *input, size_t inlen)
{
    labeled_hash_1(OP_ALG_SHAKE256, SCLOUDPLUS_HASH_LABEL_F, output, outlen, input, inlen);
}

void scloudplus_G(uint8_t *output, const uint8_t *input, size_t inlen)
{
    labeled_hash_1(OP_ALG_SHAKE256, SCLOUDPLUS_HASH_LABEL_G, output, SCLOUDPLUS_G_BYTES, input, inlen);
}

void scloudplus_H(uint8_t *output, const uint8_t *input, size_t inlen)
{
    labeled_hash_1(OP_ALG_SHA3_512, SCLOUDPLUS_HASH_LABEL_H, output, SCLOUDPLUS_HASH_BYTES, input, inlen);
}

void scloudplus_K(uint8_t *output, size_t outlen, const uint8_t *input, size_t inlen)
{
    labeled_hash_1(OP_ALG_SHAKE256, SCLOUDPLUS_HASH_LABEL_K, output, outlen, input, inlen);
}

void scloudplus_K_2(uint8_t *output, size_t outlen,
                    const uint8_t *in1, size_t in1len,
                    const uint8_t *in2, size_t in2len)
{
    const uint8_t label = SCLOUDPLUS_HASH_LABEL_K;
    scloudplus_xof_state st;
    (void)OP_hash_init(OP_ALG_SHAKE256, st.s, (int)sizeof(st.s));
    (void)OP_hash_absorb(OP_ALG_SHAKE256, st.s, (int)sizeof(st.s), &label, 1);
    if (in1len > 0u) {
        (void)OP_hash_absorb(OP_ALG_SHAKE256, st.s, (int)sizeof(st.s), in1, (int)in1len);
    }
    if (in2len > 0u) {
        (void)OP_hash_absorb(OP_ALG_SHAKE256, st.s, (int)sizeof(st.s), in2, (int)in2len);
    }
    (void)OP_hash_squeeze(OP_ALG_SHAKE256, st.s, (int)sizeof(st.s), output, (int)outlen);
    scloudplus_secure_zeroize(&st, sizeof(st));
}

#include "api.h"
#include "scloudplus_params.h"
#include "kem.h"

static const scloudplus_params_t scloudplus_params_table[] = {
    {
        "Scloudplus-128-SHAKE-packed10",
        7440u,  /* secretkeybytes */
        6096u,  /* publickeybytes */
        16u,    /* bytes */
        6160u,  /* ciphertextbytes */
        128u,   /* l */
        16u,    /* ss */
        608u,   /* m */
        608u,   /* n */
        8u,     /* mbar */
        8u,     /* nbar */
        10u,    /* logq */
        1024u,  /* q */
        0x03FFu,/* q_mask */
        3u,     /* tau */
        4u,     /* secret_bd */
        2u,     /* error_bd */
        3u,     /* msg_scale_bits */
        5u,     /* bw_k */
        64u,    /* mu */
        32u,    /* bw_n */
        16u,    /* bw_complex */
        2u,     /* subm */
        760u,   /* a_bytes_per_row */
        16u,    /* seeda_bytes */
        64u,    /* hash_bytes */
        128u,   /* g_bytes */
        64u,    /* kem_z_bytes */
        1216u,  /* pke_sk */
        6096u,  /* pk */
        6080u,  /* c1 */
        80u,    /* c2 */
        6160u,  /* ctx */
        7440u,  /* kem_sk */
        0u,     /* sample_use_shake256 (SHAKE128) */
        0u      /* is_rbw (BW32) */
    },
    {
        "Scloudplus-192-SHAKE-packed10",
        13872u, /* secretkeybytes */
        11456u, /* publickeybytes */
        24u,    /* bytes */
        12645u, /* ciphertextbytes */
        192u,   /* l */
        24u,    /* ss */
        832u,   /* m */
        832u,   /* n */
        12u,    /* mbar */
        11u,    /* nbar */
        10u,    /* logq */
        1024u,  /* q */
        0x03FFu,/* q_mask */
        3u,     /* tau */
        2u,     /* secret_bd */
        2u,     /* error_bd */
        3u,     /* msg_scale_bits */
        7u,     /* bw_k */
        192u,   /* mu */
        128u,   /* bw_n */
        64u,    /* bw_complex */
        1u,     /* subm */
        1040u,  /* a_bytes_per_row */
        16u,    /* seeda_bytes */
        64u,    /* hash_bytes */
        128u,   /* g_bytes */
        64u,    /* kem_z_bytes */
        2288u,  /* pke_sk */
        11456u, /* pk */
        12480u, /* c1 */
        165u,   /* c2 */
        12645u, /* ctx */
        13872u, /* kem_sk */
        0u,     /* sample_use_shake256 (SHAKE128) */
        0u      /* is_rbw (BW128) */
    },
    {
        "Scloudplus-256-SHAKE-packed10",
        19680u, /* secretkeybytes */
        16296u, /* publickeybytes */
        32u,    /* bytes */
        17925u, /* ciphertextbytes */
        256u,   /* l */
        32u,    /* ss */
        1184u,  /* m */
        1184u,  /* n */
        12u,    /* mbar */
        11u,    /* nbar */
        10u,    /* logq */
        1024u,  /* q */
        0x03FFu,/* q_mask */
        4u,     /* tau */
        6u,     /* secret_bd */
        6u,     /* error_bd */
        4u,     /* msg_scale_bits */
        7u,     /* bw_k */
        256u,   /* mu */
        128u,   /* bw_n */
        64u,    /* bw_complex */
        1u,     /* subm */
        1480u,  /* a_bytes_per_row */
        16u,    /* seeda_bytes */
        64u,    /* hash_bytes */
        128u,   /* g_bytes */
        64u,    /* kem_z_bytes */
        3256u,  /* pke_sk */
        16296u, /* pk */
        17760u, /* c1 */
        165u,   /* c2 */
        17925u, /* ctx */
        19680u, /* kem_sk */
        1u,     /* sample_use_shake256 (SHAKE256) */
        1u      /* is_rbw (RBW128) */
    }
};

const scloudplus_params_t *g_scloudplus_params = &scloudplus_params_table[SCLOUDPLUS_128];

const scloudplus_params_t *SCLOUDPLUS_get_params(scloudplus_level_t level)
{
    if (level < SCLOUDPLUS_128 || level > SCLOUDPLUS_256) {
        return NULL;
    }
    return &scloudplus_params_table[level];
}

int SCLOUDPLUS_select_level(scloudplus_level_t level)
{
    const scloudplus_params_t *params = SCLOUDPLUS_get_params(level);
    if (params == NULL) {
        return -1;
    }
    g_scloudplus_params = params;
    return 0;
}

int crypto_kem_keypair(scloudplus_level_t level, uint8_t *pk, uint8_t *sk)
{
    if (SCLOUDPLUS_select_level(level) != 0) {
        return -1;
    }
    return scloud_kemkeygen(pk, sk);
}

int crypto_kem_enc(scloudplus_level_t level, uint8_t *ct, uint8_t *ss, const uint8_t *pk)
{
    if (SCLOUDPLUS_select_level(level) != 0) {
        return -1;
    }
    return scloud_kemencaps(pk, ct, ss);
}

int crypto_kem_dec(scloudplus_level_t level, uint8_t *ss, const uint8_t *ct, const uint8_t *sk)
{
    if (SCLOUDPLUS_select_level(level) != 0) {
        return -1;
    }
    return scloud_kemdecaps(sk, ct, ss);
}

int SCLOUDPLUS_crypto_kem_keypair(scloudplus_level_t level, uint8_t *pk, uint8_t *sk)
{
    return crypto_kem_keypair(level, pk, sk);
}

int SCLOUDPLUS_crypto_kem_enc(scloudplus_level_t level, uint8_t *ct, uint8_t *ss, const uint8_t *pk)
{
    return crypto_kem_enc(level, ct, ss, pk);
}

int SCLOUDPLUS_crypto_kem_dec(scloudplus_level_t level, uint8_t *ss, const uint8_t *ct, const uint8_t *sk)
{
    return crypto_kem_dec(level, ss, ct, sk);
}

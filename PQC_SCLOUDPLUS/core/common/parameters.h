#ifndef PQC_SCLOUDPLUS_PARAMETERS_H
#define PQC_SCLOUDPLUS_PARAMETERS_H

#include "api.h"
#include "scloudplus_params.h"

#undef CRYPTO_SECRETKEYBYTES
#undef CRYPTO_PUBLICKEYBYTES
#undef CRYPTO_BYTES
#undef CRYPTO_CIPHERTEXTBYTES
#undef CRYPTO_ALGNAME

#define CRYPTO_SECRETKEYBYTES  (g_scloudplus_params->secretkeybytes)
#define CRYPTO_PUBLICKEYBYTES  (g_scloudplus_params->publickeybytes)
#define CRYPTO_BYTES           (g_scloudplus_params->bytes)
#define CRYPTO_CIPHERTEXTBYTES (g_scloudplus_params->ciphertextbytes)
#define CRYPTO_ALGNAME         (g_scloudplus_params->algname)

#define SCLOUDPLUS_L                (g_scloudplus_params->l)
#define SCLOUDPLUS_SS               (g_scloudplus_params->ss)
#define SCLOUDPLUS_M                (g_scloudplus_params->m)
#define SCLOUDPLUS_N                (g_scloudplus_params->n)
#define SCLOUDPLUS_MBAR             (g_scloudplus_params->mbar)
#define SCLOUDPLUS_NBAR             (g_scloudplus_params->nbar)
#define SCLOUDPLUS_LOGQ             10u
#define SCLOUDPLUS_Q                1024u
#define SCLOUDPLUS_Q_MASK           0x03FFu
#define SCLOUDPLUS_TAU              (g_scloudplus_params->tau)
#define SCLOUDPLUS_SECRET_BD        (g_scloudplus_params->secret_bd)
#define SCLOUDPLUS_ERROR_BD         (g_scloudplus_params->error_bd)
#define SCLOUDPLUS_MSG_SCALE_BITS   (g_scloudplus_params->msg_scale_bits)
#define SCLOUDPLUS_BW_K             (g_scloudplus_params->bw_k)
#define SCLOUDPLUS_MU               (g_scloudplus_params->mu)
#define SCLOUDPLUS_BW_N             (g_scloudplus_params->bw_n)
#define SCLOUDPLUS_BW_COMPLEX       (g_scloudplus_params->bw_complex)
#define SCLOUDPLUS_SUBM             (g_scloudplus_params->subm)
#define SCLOUDPLUS_A_BYTES_PER_ROW  (g_scloudplus_params->a_bytes_per_row)
#define SCLOUDPLUS_SAMPLE_SHAKE256  (g_scloudplus_params->sample_use_shake256)
#define SCLOUDPLUS_IS_RBW           (g_scloudplus_params->is_rbw)

/* Fixed across 128 / 192 / 256 SHAKE-packed10 parameter sets */
#define SCLOUDPLUS_SEEDA_BYTES          16u
#define SCLOUDPLUS_HASH_BYTES           64u
#define SCLOUDPLUS_G_BYTES              128u
#define SCLOUDPLUS_KEM_Z_BYTES          64u
#define SCLOUDPLUS_KEYGEN_COINS_BYTES   64u
#define SCLOUDPLUS_KEYGEN_R1_BYTES      64u
#define SCLOUDPLUS_KEYGEN_R2_BYTES      64u
#define SCLOUDPLUS_KEYGEN_EXPAND_BYTES  (SCLOUDPLUS_SEEDA_BYTES + SCLOUDPLUS_KEYGEN_R1_BYTES + SCLOUDPLUS_KEYGEN_R2_BYTES)
#define SCLOUDPLUS_ENC_COINS_BYTES      64u
#define SCLOUDPLUS_ENC_R1_BYTES         64u
#define SCLOUDPLUS_ENC_R2_BYTES         64u
#define SCLOUDPLUS_ENC_EXPAND_BYTES     (SCLOUDPLUS_ENC_R1_BYTES + SCLOUDPLUS_ENC_R2_BYTES)

#define SCLOUDPLUS_PKE_SK  (g_scloudplus_params->pke_sk)
#define SCLOUDPLUS_PK      (g_scloudplus_params->pk)
#define SCLOUDPLUS_C1      (g_scloudplus_params->c1)
#define SCLOUDPLUS_C2      (g_scloudplus_params->c2)
#define SCLOUDPLUS_CTX     (g_scloudplus_params->ctx)
#define SCLOUDPLUS_KEM_SK  (g_scloudplus_params->kem_sk)

#define SCLOUDPLUS_MAX_SS          32u
#define SCLOUDPLUS_MAX_MBAR        12u
#define SCLOUDPLUS_MAX_NBAR        11u
#define SCLOUDPLUS_MAX_BW_COMPLEX  64u

#endif

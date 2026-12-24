/*
Copyright (c) 2026 Ying Liu.
Organization: State Key Laboratory of Cyberspace Security Defense,Institute of Information Engineering, CAS
              School of Cyber Security, University of Chinese Academy of Sciences
File Description: Defines parameter constants for the reference POLARLAC-Light implementation.
*/

#ifndef PARAM_H
#define PARAM_H
#define LAC_INSTANCE "POLARLAC-Light"

#define SM3_DIGEST_BYTES 32
#define KEM_SEED_LEN_BYTES 64
#define PK_SEED_LEN_BYTES 16
#define PKE_EXPANDED_SEED_BYTES (PK_SEED_LEN_BYTES + KEM_SEED_LEN_BYTES)

#define RL_KEM_N 256
#define RL_KEM_N_LEN_BYTES 32
#define RL_KEM_K 2
#define RL_KEM_Q 257
#define QINV -255
#define MESSAGE_LEN_BYTES 16
#define CODE_LEN 32 // polar code length(in bytes)
#define RL_KEM_Lv 256  // number of retained encoded bits
/* A code bit of one adds floor(q/2). The decoder uses ceil(q/2) for indexing. */
#define MESSAGE_EMBED (RL_KEM_Q / 2)
#define RATIO ((RL_KEM_Q + 1) / 2)
#define PK_ZERO_SELECTOR_BYTES 1
#define PK_ZERO_SELECTOR_BITS (PK_ZERO_SELECTOR_BYTES * 8)
#define MLWE_VEC_COEFFS (RL_KEM_K * RL_KEM_N)
#define PK_POLY_BYTES (RL_KEM_N + PK_ZERO_SELECTOR_BYTES)
#define PK_LEN_BYTES (RL_KEM_K * PK_POLY_BYTES)
#define D_C1_BITS 7
#define C1_POLY_BYTES ((RL_KEM_N * D_C1_BITS) / 8)
#define C1_LEN_BYTES (RL_KEM_K * C1_POLY_BYTES)
#define C2_LEN_BYTES ((RL_KEM_Lv * D_C2_BITS) / 8) // packed c2 byte length
#define SK_LEN_BYTES (MLWE_VEC_COEFFS * 2) // raw NTT-domain secret vector, int16_t per coefficient
#define D_C2_BITS 3 // number of quantization bits retained per c2 coefficient
#define SS_KEY_BYTES MESSAGE_LEN_BYTES
/// @brief Byte length of the raw cached NTT-domain secret vector.
#define SK_NTT_LEN_BYTES     SK_LEN_BYTES
/// @brief Byte length of the serialized public key `pk = seed_a || zero_selector(b_ntt_vec)`.
#define PKE_PUBLIC_KEY_BYTES  (PK_SEED_LEN_BYTES + PK_LEN_BYTES)
/// @brief Byte length of the serialized secret key `sk = raw_s_ntt_vec`.
#define PKE_SECRET_KEY_BYTES  SK_NTT_LEN_BYTES
/// @brief Byte length of the serialized ciphertext `c = packed_c1 || packed_c2`.
#define PKE_CIPHERTEXT_BYTES  (C1_LEN_BYTES + C2_LEN_BYTES)
/// @brief Byte length of the message processed by the PKE layer.
#define PKE_MESSAGE_BYTES     MESSAGE_LEN_BYTES

#define KEM_REJECT_SEED_BYTES PKE_MESSAGE_BYTES
#define KEM_SK_BYTES (PKE_SECRET_KEY_BYTES + PKE_PUBLIC_KEY_BYTES + KEM_REJECT_SEED_BYTES)
#define KEM_SS_BYTES SS_KEY_BYTES



#endif

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "operator_interface.h" 
#include "sm3.h"
#include "sha256.h"

#ifndef SHA3_HARDWARE_IMPL

#define OPH_NROUNDS 24
#define OPH_ROL(a, offset) ((a << offset) ^ (a >> (64 - offset)))

#define OPH_SHAKE128_RATE 168
#define OPH_SHAKE256_RATE 136
#define OPH_SHA3_256_RATE 136
#define OPH_SHA3_512_RATE 72
#define OPH_SHA3_384_RATE 104
#define USE_HARDWARE_HASH

#define CSR_IDX 25
#define GET_POS(s)       ((uint32_t)((s)[25] & 0x7FFFFFFF))
#define SET_POS(s, v)    ((s)[25] = ((s)[25] & 0x8000000000000000ULL) | (v))

#define IS_FINALIZED(s)  ((s)[CSR_IDX] >> 63)
#define SET_FINALIZED(s) ((s)[CSR_IDX] |= 0x8000000000000000ULL)


// --- 内部辅助函数 ---

static uint64_t oph_load64(const uint8_t x[8]) {
    uint32_t i;
    uint64_t r = 0;
    for (i = 0; i < 8; i++)
        r |= (uint64_t)x[i] << 8 * i;
    return r;
}

static void oph_store64(uint8_t x[8], uint64_t u) {
    uint32_t i;
    for (i = 0; i < 8; i++)
        x[i] = u >> 8 * i;
}

static const uint64_t OPH_KeccakF_RoundConstants[OPH_NROUNDS] = {
    (uint64_t)0x0000000000000001ULL, (uint64_t)0x0000000000008082ULL,
    (uint64_t)0x800000000000808aULL, (uint64_t)0x8000000080008000ULL,
    (uint64_t)0x000000000000808bULL, (uint64_t)0x0000000080000001ULL,
    (uint64_t)0x8000000080008081ULL, (uint64_t)0x8000000000008009ULL,
    (uint64_t)0x000000000000008aULL, (uint64_t)0x0000000000000088ULL,
    (uint64_t)0x0000000080008009ULL, (uint64_t)0x000000008000000aULL,
    (uint64_t)0x000000008000808bULL, (uint64_t)0x800000000000008bULL,
    (uint64_t)0x8000000000008089ULL, (uint64_t)0x8000000000008003ULL,
    (uint64_t)0x8000000000008002ULL, (uint64_t)0x8000000000000080ULL,
    (uint64_t)0x000000000000800aULL, (uint64_t)0x800000008000000aULL,
    (uint64_t)0x8000000080008081ULL, (uint64_t)0x8000000000008080ULL,
    (uint64_t)0x0000000080000001ULL, (uint64_t)0x8000000080008008ULL};

static void oph_permute(uint64_t state[25]) {
    int32_t round;
    uint64_t Aba, Abe, Abi, Abo, Abu;
    uint64_t Aga, Age, Agi, Ago, Agu;
    uint64_t Aka, Ake, Aki, Ako, Aku;
    uint64_t Ama, Ame, Ami, Amo, Amu;
    uint64_t Asa, Ase, Asi, Aso, Asu;
    uint64_t BCa, BCe, BCi, BCo, BCu;
    uint64_t Da, De, Di, Do, Du;
    uint64_t Eba, Ebe, Ebi, Ebo, Ebu;
    uint64_t Ega, Ege, Egi, Ego, Egu;
    uint64_t Eka, Eke, Eki, Eko, Eku;
    uint64_t Ema, Eme, Emi, Emo, Emu;
    uint64_t Esa, Ese, Esi, Eso, Esu;

    Aba = state[0];  Abe = state[1];  Abi = state[2];  Abo = state[3];  Abu = state[4];
    Aga = state[5];  Age = state[6];  Agi = state[7];  Ago = state[8];  Agu = state[9];
    Aka = state[10]; Ake = state[11]; Aki = state[12]; Ako = state[13]; Aku = state[14];
    Ama = state[15]; Ame = state[16]; Ami = state[17]; Amo = state[18]; Amu = state[19];
    Asa = state[20]; Ase = state[21]; Asi = state[22]; Aso = state[23]; Asu = state[24];

    for (round = 0; round < OPH_NROUNDS; round += 2) {
        BCa = Aba ^ Aga ^ Aka ^ Ama ^ Asa;
        BCe = Abe ^ Age ^ Ake ^ Ame ^ Ase;
        BCi = Abi ^ Agi ^ Aki ^ Ami ^ Asi;
        BCo = Abo ^ Ago ^ Ako ^ Amo ^ Aso;
        BCu = Abu ^ Agu ^ Aku ^ Amu ^ Asu;
        Da = BCu ^ OPH_ROL(BCe, 1);
        De = BCa ^ OPH_ROL(BCi, 1);
        Di = BCe ^ OPH_ROL(BCo, 1);
        Do = BCi ^ OPH_ROL(BCu, 1);
        Du = BCo ^ OPH_ROL(BCa, 1);

        Aba ^= Da; BCa = Aba;
        Age ^= De; BCe = OPH_ROL(Age, 44);
        Aki ^= Di; BCi = OPH_ROL(Aki, 43);
        Amo ^= Do; BCo = OPH_ROL(Amo, 21);
        Asu ^= Du; BCu = OPH_ROL(Asu, 14);
        Eba = BCa ^ ((~BCe) & BCi);
        Eba ^= (uint64_t)OPH_KeccakF_RoundConstants[round];
        Ebe = BCe ^ ((~BCi) & BCo);
        Ebi = BCi ^ ((~BCo) & BCu);
        Ebo = BCo ^ ((~BCu) & BCa);
        Ebu = BCu ^ ((~BCa) & BCe);

        Abo ^= Do; BCa = OPH_ROL(Abo, 28);
        Agu ^= Du; BCe = OPH_ROL(Agu, 20);
        Aka ^= Da; BCi = OPH_ROL(Aka, 3);
        Ame ^= De; BCo = OPH_ROL(Ame, 45);
        Asi ^= Di; BCu = OPH_ROL(Asi, 61);
        Ega = BCa ^ ((~BCe) & BCi);
        Ege = BCe ^ ((~BCi) & BCo);
        Egi = BCi ^ ((~BCo) & BCu);
        Ego = BCo ^ ((~BCu) & BCa);
        Egu = BCu ^ ((~BCa) & BCe);

        Abe ^= De; BCa = OPH_ROL(Abe, 1);
        Agi ^= Di; BCe = OPH_ROL(Agi, 6);
        Ako ^= Do; BCi = OPH_ROL(Ako, 25);
        Amu ^= Du; BCo = OPH_ROL(Amu, 8);
        Asa ^= Da; BCu = OPH_ROL(Asa, 18);
        Eka = BCa ^ ((~BCe) & BCi);
        Eke = BCe ^ ((~BCi) & BCo);
        Eki = BCi ^ ((~BCo) & BCu);
        Eko = BCo ^ ((~BCu) & BCa);
        Eku = BCu ^ ((~BCa) & BCe);

        Abu ^= Du; BCa = OPH_ROL(Abu, 27);
        Aga ^= Da; BCe = OPH_ROL(Aga, 36);
        Ake ^= De; BCi = OPH_ROL(Ake, 10);
        Ami ^= Di; BCo = OPH_ROL(Ami, 15);
        Aso ^= Do; BCu = OPH_ROL(Aso, 56);
        Ema = BCa ^ ((~BCe) & BCi);
        Eme = BCe ^ ((~BCi) & BCo);
        Emi = BCi ^ ((~BCo) & BCu);
        Emo = BCo ^ ((~BCu) & BCa);
        Emu = BCu ^ ((~BCa) & BCe);

        Abi ^= Di; BCa = OPH_ROL(Abi, 62);
        Ago ^= Do; BCe = OPH_ROL(Ago, 55);
        Aku ^= Du; BCi = OPH_ROL(Aku, 39);
        Ama ^= Da; BCo = OPH_ROL(Ama, 41);
        Ase ^= De; BCu = OPH_ROL(Ase, 2);
        Esa = BCa ^ ((~BCe) & BCi);
        Ese = BCe ^ ((~BCi) & BCo);
        Esi = BCi ^ ((~BCo) & BCu);
        Eso = BCo ^ ((~BCu) & BCa);
        Esu = BCu ^ ((~BCa) & BCe);

        BCa = Eba ^ Ega ^ Eka ^ Ema ^ Esa;
        BCe = Ebe ^ Ege ^ Eke ^ Eme ^ Ese;
        BCi = Ebi ^ Egi ^ Eki ^ Emi ^ Esi;
        BCo = Ebo ^ Ego ^ Eko ^ Emo ^ Eso;
        BCu = Ebu ^ Egu ^ Eku ^ Emu ^ Esu;

        Da = BCu ^ OPH_ROL(BCe, 1);
        De = BCa ^ OPH_ROL(BCi, 1);
        Di = BCe ^ OPH_ROL(BCo, 1);
        Do = BCi ^ OPH_ROL(BCu, 1);
        Du = BCo ^ OPH_ROL(BCa, 1);

        Eba ^= Da; BCa = Eba;
        Ege ^= De; BCe = OPH_ROL(Ege, 44);
        Eki ^= Di; BCi = OPH_ROL(Eki, 43);
        Emo ^= Do; BCo = OPH_ROL(Emo, 21);
        Esu ^= Du; BCu = OPH_ROL(Esu, 14);
        Aba = BCa ^ ((~BCe) & BCi);
        Aba ^= (uint64_t)OPH_KeccakF_RoundConstants[round + 1];
        Abe = BCe ^ ((~BCi) & BCo);
        Abi = BCi ^ ((~BCo) & BCu);
        Abo = BCo ^ ((~BCu) & BCa);
        Abu = BCu ^ ((~BCa) & BCe);

        Ebo ^= Do; BCa = OPH_ROL(Ebo, 28);
        Egu ^= Du; BCe = OPH_ROL(Egu, 20);
        Eka ^= Da; BCi = OPH_ROL(Eka, 3);
        Eme ^= De; BCo = OPH_ROL(Eme, 45);
        Esi ^= Di; BCu = OPH_ROL(Esi, 61);
        Aga = BCa ^ ((~BCe) & BCi);
        Age = BCe ^ ((~BCi) & BCo);
        Agi = BCi ^ ((~BCo) & BCu);
        Ago = BCo ^ ((~BCu) & BCa);
        Agu = BCu ^ ((~BCa) & BCe);

        Ebe ^= De; BCa = OPH_ROL(Ebe, 1);
        Egi ^= Di; BCe = OPH_ROL(Egi, 6);
        Eko ^= Do; BCi = OPH_ROL(Eko, 25);
        Emu ^= Du; BCo = OPH_ROL(Emu, 8);
        Esa ^= Da; BCu = OPH_ROL(Esa, 18);
        Aka = BCa ^ ((~BCe) & BCi);
        Ake = BCe ^ ((~BCi) & BCo);
        Aki = BCi ^ ((~BCo) & BCu);
        Ako = BCo ^ ((~BCu) & BCa);
        Aku = BCu ^ ((~BCa) & BCe);

        Ebu ^= Du; BCa = OPH_ROL(Ebu, 27);
        Ega ^= Da; BCe = OPH_ROL(Ega, 36);
        Eke ^= De; BCi = OPH_ROL(Eke, 10);
        Emi ^= Di; BCo = OPH_ROL(Emi, 15);
        Eso ^= Do; BCu = OPH_ROL(Eso, 56);
        Ama = BCa ^ ((~BCe) & BCi);
        Ame = BCe ^ ((~BCi) & BCo);
        Ami = BCi ^ ((~BCo) & BCu);
        Amo = BCo ^ ((~BCu) & BCa);
        Amu = BCu ^ ((~BCa) & BCe);

        Ebi ^= Di; BCa = OPH_ROL(Ebi, 62);
        Ego ^= Do; BCe = OPH_ROL(Ego, 55);
        Eku ^= Du; BCi = OPH_ROL(Eku, 39);
        Ema ^= Da; BCo = OPH_ROL(Ema, 41);
        Ese ^= De; BCu = OPH_ROL(Ese, 2);
        Asa = BCa ^ ((~BCe) & BCi);
        Ase = BCe ^ ((~BCi) & BCo);
        Asi = BCi ^ ((~BCo) & BCu);
        Aso = BCo ^ ((~BCu) & BCa);
        Asu = BCu ^ ((~BCa) & BCe);
    }

    state[0] = Aba;  state[1] = Abe;  state[2] = Abi;  state[3] = Abo;  state[4] = Abu;
    state[5] = Aga;  state[6] = Age;  state[7] = Agi;  state[8] = Ago;  state[9] = Agu;
    state[10] = Aka; state[11] = Ake; state[12] = Aki; state[13] = Ako; state[14] = Aku;
    state[15] = Ama; state[16] = Ame; state[17] = Ami; state[18] = Amo; state[19] = Amu;
    state[20] = Asa; state[21] = Ase; state[22] = Asi; state[23] = Aso; state[24] = Asu;
}

static int32_t get_alg_params(uint8_t alg, uint32_t *rate, uint8_t *padding) {
    switch (alg) {
        case OP_ALG_SHAKE128: *rate = OPH_SHAKE128_RATE; *padding = 0x1F; break;
        case OP_ALG_SHAKE256: *rate = OPH_SHAKE256_RATE; *padding = 0x1F; break;
        case OP_ALG_SHA3_256: *rate = OPH_SHA3_256_RATE; *padding = 0x06; break;
        case OP_ALG_SHA3_384: *rate = OPH_SHA3_384_RATE; *padding = 0x06; break;
        case OP_ALG_SHA3_512: *rate = OPH_SHA3_512_RATE; *padding = 0x06; break;
        default: return -1;
    }
    return 0;
}

static void oph_init(uint64_t s[25]) {
    uint32_t i;
    for (i = 0; i < 25; i++)
        s[i] = 0;
}

static uint32_t oph_absorb(uint64_t s[25], uint32_t pos,
                                  uint32_t r, const uint8_t *in,
                                  size_t inlen) {
    uint32_t i;
    while (pos + inlen >= r) {
        for (i = pos; i < r; i++)
            s[i / 8] ^= (uint64_t)*in++ << 8 * (i % 8);
        inlen -= r - pos;
        oph_permute(s);
        pos = 0;
    }
    for (i = pos; i < pos + inlen; i++)
        s[i / 8] ^= (uint64_t)*in++ << 8 * (i % 8);
    return i;
}

static void oph_finalize(uint64_t s[25], uint32_t pos, uint32_t r, uint8_t p) {
    s[pos / 8] ^= (uint64_t)p << 8 * (pos % 8);
    s[r / 8 - 1] ^= 1ULL << 63;
}

static uint32_t oph_squeeze(uint8_t *out, size_t outlen, uint64_t s[25],
                                   uint32_t pos, uint32_t r) {
    uint32_t i;
    while (outlen) {
        if (pos == r) {
            oph_permute(s);
            pos = 0;
        }
        for (i = pos; i < r && i < pos + outlen; i++)
            *out++ = s[i / 8] >> 8 * (i % 8);
        outlen -= i - pos;
        pos = i;
    }
    return pos;
}

static void oph_absorb_once(uint64_t s[25], uint32_t r,
                               const uint8_t *in, size_t inlen, uint8_t p) {
    uint32_t i;
    oph_init(s);

    while (inlen >= r) {
        for (i = 0; i < r / 8; i++)
            s[i] ^= oph_load64(in + 8 * i);
        in += r;
        inlen -= r;
        oph_permute(s);
    }
    for (i = 0; i < inlen; i++)
        s[i / 8] ^= (uint64_t)in[i] << 8 * (i % 8);
    
    s[i / 8] ^= (uint64_t)p << 8 * (i % 8);
    s[(r - 1) / 8] ^= 1ULL << 63;
}

/**
#define OP_ALG_SHA3_256   0
#define OP_ALG_SHA3_512   1
#define OP_ALG_SM3      2
#define OP_ALG_SHAKE128 3    
#define OP_ALG_SHAKE256 4
#define OP_ALG_SHA3_384   5
 */
/* Validate the caller-supplied state capacity before reading its contents. */
static int op_hash_state_ok(uint8_t alg, const void *s, int s_len)
{
    size_t required;
    if (s == NULL || s_len < 0) return 0;
    switch (alg) {
    case OP_ALG_SHA256: required = sizeof(SHA256_CTX); break;
    case OP_ALG_SM3: required = sizeof(SM3_STATE); break;
    case OP_ALG_SHAKE128: case OP_ALG_SHAKE256:
    case OP_ALG_SHA3_256: case OP_ALG_SHA3_384: case OP_ALG_SHA3_512:
        required = OP_STATE_SIZE_SHA3; break;
    default: return 0;
    }
    return (size_t)s_len >= required;
}

int32_t OP_hash_init(uint8_t alg, void *s, int32_t s_len) {
    if (!op_hash_state_ok(alg, s, s_len)) return OP_FAILURE;
    switch (alg)
    {
    case OP_ALG_SHA256:
        if ((size_t)s_len < sizeof(SHA256_CTX)) {
            return OP_FAILURE;
        }
        SHA256_Init((SHA256_CTX *)s);
        return OP_SUCCESS;
    case OP_ALG_SM3:
        if ((size_t)s_len < sizeof(SM3_STATE)) {
            return OP_FAILURE;
        }
        SM3_init((SM3_STATE*)s);
        return OP_SUCCESS;
    case OP_ALG_SHAKE128:
    case OP_ALG_SHAKE256:
    case OP_ALG_SHA3_256:
    case OP_ALG_SHA3_384:
    case OP_ALG_SHA3_512:
        if (s_len < OP_STATE_SIZE_SHA3) {
            return OP_FAILURE;
        }
        memset(s, 0, s_len);
        break;
    default:
        return OP_FAILURE;
    }
    return 0;
}

int32_t OP_hash_absorb(uint8_t alg, void *s, int32_t s_len, const void *input, int32_t input_len) {
    if (!op_hash_state_ok(alg, s, s_len) || input_len < 0 ||
        (input == NULL && input_len != 0)) return OP_FAILURE;
    (void)s_len;
    if (input_len == 0 && (alg == OP_ALG_SHA256 || alg == OP_ALG_SM3)) return OP_SUCCESS;
    if (alg == OP_ALG_SHA256) {
        SHA256_CTX *state = (SHA256_CTX *)s;
        SHA256_Update(state, input, input_len);
        return 0;
    } else if (alg == OP_ALG_SM3) {
        SM3_STATE *state = (SM3_STATE *)s;
        SM3_process(state, (unsigned char *)input, input_len);
        return 0;
    } else {
        uint64_t *state = (uint64_t *)s;
        uint32_t rate;
        uint8_t padding;

        if (get_alg_params(alg, &rate, &padding) != 0) return -1;
        
        uint32_t pos = GET_POS(state);
        if (IS_FINALIZED(state) || pos >= rate) return OP_FAILURE;
        pos = oph_absorb(state, pos, rate, (const uint8_t*)input, input_len);
        SET_POS(state, pos);
        return 0;
    }
}

int32_t OP_hash_squeeze(uint8_t alg, void *s, int32_t s_len, void *output, int32_t output_len) {
    if (!op_hash_state_ok(alg, s, s_len) || output_len < 0 ||
        (output == NULL && output_len != 0)) return OP_FAILURE;
    if ((alg == OP_ALG_SHA256 || alg == OP_ALG_SM3) && output_len != 32)
        return OP_FAILURE;
    if (output_len == 0) return OP_SUCCESS;
    (void)s_len;
    if (alg == OP_ALG_SHA256) {
        SHA256_CTX *state = (SHA256_CTX *)s;
        SHA256_Final((unsigned char *)output, state);
        return 0;
    } else if (alg == OP_ALG_SM3) {
        SM3_STATE *state = (SM3_STATE *)s;
        SM3_done(state, (unsigned char *)output);
        return 0;
    } else {
        uint64_t *state = (uint64_t *)s;
        uint8_t *out = (uint8_t *)output;

        uint32_t rate;
        uint8_t padding;
        
        if (get_alg_params(alg, &rate, &padding) != 0) return -1;

        uint32_t pos = GET_POS(state);
        if (pos > rate) return OP_FAILURE;
        if (!IS_FINALIZED(state)) {
            ((uint8_t *)state)[pos] ^= padding;
            ((uint8_t *)state)[rate - 1] ^= 0x80;
            
            oph_permute(state);
            
            pos = 0;
            SET_FINALIZED(state);
        }
        pos = oph_squeeze(out, output_len, state, pos, rate);
        SET_POS(state, pos);
        return 0;
    }
}

/**
 * @brief OP_hash 软件参考
 * 
 */
int32_t OP_hash(uint8_t alg, uint8_t mode, int32_t n, const void *input, int32_t input_len, uint8_t link_count, void *output) {
    // 基础参数检查
    if (input == NULL || output == NULL || input_len < 0 || n <= 0) {
        return -1;
    }
    if (mode > 0) {
        if (input_len<34) {
            return -1;
        }
        // 哈希链模式
        uint8_t *ptr=(uint8_t *)input;
        uint8_t *hash=ptr+input_len-32;
        uint8_t *addr=hash-1;
        for (uint8_t i = 0; i < link_count; i++) {
            if (OP_hash(alg, 0, n, input, input_len, 0, hash) != 0) {
                return -1;
            }
            *addr = *addr+1;
        }
        // 最终输出结果
        memcpy(output, hash, 32);
        return 0;
    }
    if (alg == OP_ALG_SHA256) {
        // 调用 SHA-256 实现
        if (n != 32) {
            return -1; // SHA-256 输出长度固定为32字节
        }
        SHA256_CTX ctx;
        SHA256_Init(&ctx);
        SHA256_Update(&ctx, input, input_len);
        SHA256_Final(output, &ctx);
        return 0;       
    } else if (alg == OP_ALG_SM3) {
        // 调用 SM3 实现
        if (n != 32) {
            return -1; // SM3 输出长度固定为32字节
        }
        SM3_256((unsigned char *)input, input_len, (unsigned char *)output);
        return 0;
    }

    uint64_t s[25];
    uint8_t *out_ptr = (uint8_t *)output;
    const uint8_t *in_ptr = (const uint8_t *)input;
    uint32_t rate;
    uint8_t padding;

    // 1. 根据算法选择参数
    switch (alg) {
        case OP_ALG_SHAKE128:
            rate = OPH_SHAKE128_RATE;
            padding = 0x1F;
            break;
        case OP_ALG_SHAKE256:
            rate = OPH_SHAKE256_RATE;
            padding = 0x1F;
            break;
        case OP_ALG_SHA3_256:
            if (n != 32) return -1;
            rate = OPH_SHA3_256_RATE;
            padding = 0x06;
            break;
        case OP_ALG_SHA3_384:
            if (n != 48) return -1;
            rate = OPH_SHA3_384_RATE;
            padding = 0x06;
            break;
        case OP_ALG_SHA3_512:
            if (n != 64) return -1;
            rate = OPH_SHA3_512_RATE;
            padding = 0x06;
            break;
        default:
            return -1; // 不支持的算法
    }

    // 2. 核心逻辑执行
    
    if (alg == OP_ALG_SHA3_256 || alg == OP_ALG_SHA3_512 || alg == OP_ALG_SHA3_384) {
        oph_absorb_once(s, rate, in_ptr, (size_t)input_len, padding);
        oph_permute(s);
        
        uint32_t i;
        for (i = 0; i < (uint32_t)n / 8; i++) {
            oph_store64(out_ptr + 8 * i, s[i]);
        }
        return 0;
    }

    oph_init(s);
    uint32_t pos = 0;
    pos = oph_absorb(s, pos, rate, in_ptr, (size_t)input_len);
    oph_finalize(s, pos, rate, padding);
    
    pos = rate; 
    oph_squeeze(out_ptr, (size_t)n, s, pos, rate);

    return 0;
}

#endif

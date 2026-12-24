/*
Copyright (c) 2026 Ying Liu, Yu Zhang, Ziyao Liu.
Organization: State Key Laboratory of Cyberspace Security Defense,Institute of Information Engineering, CAS
              School of Cyber Security, University of Chinese Academy of Sciences
File Description: Implements polynomial compression, encoding, and arithmetic helpers for the reference POLARLAC-Light instance.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "params.h"
#include "poly.h"
#include "ntt.h"
#include "polar.h"

/// @brief Reciprocal precision used by the fixed-point `c2` compression helper.
#define RECIP_K 24u
/// @brief Fixed-point reciprocal approximation of `1 / RL_KEM_Q`.
/// @details This constant lets the implementation replace a runtime division by
///          a multiply-and-shift sequence during `c2` compression.
#define RECIP_Q (((1u << RECIP_K) + (RL_KEM_Q / 2u)) / RL_KEM_Q)


// // Definitions for tables declared extern in poly.h


static const int64_t llr_table[] = {282771228230602, 848313684691808, 1413856141153012, 1979398597614216, 2544941054075421, 3110483510536626, 3676025966997831, 4241568423459035, 4807110879920239, 5372653336381444, 5938195792842649, 6503738249303854, 7069280705765057, 7634823162226264, 8200365618687466, 8765908075148674, 9331450531609876, 9896992988071082, 10462535444532286, 11028077900993492, 11593620357454694, 12159162813915902, 12724705270377106, 13290247726838310, 13855790183299514, 14421332639760722, 14986875096221924, 15552417552683126, 16117960009144332, 16683502465605536, 17249044922066740, 17814587378527948, 18380129834989152, 18945672291450356, 19511214747911560, 20076757204372764, 20642299660833960, 21207842117295156, 21773384573756308, 22338927030217360, 22904469486678084, 23470011943137788, 24035554399594288, 24601096856040752, 25166639312455752, 25732181768772164, 26297724224779640, 26863266679818984, 27428809131824464, 27994351574322660, 28559893987027644, 29125436306368924, 29690978333134180, 30256519443047880, 30822057679811944, 31387586913020080, 31953087932579928, 32518500548307940, 33083636228633600, 33647905029360048, 34209466654048260, 34762635746612712, 35290364538829416, 35745885509244944, 36028797018963960, 36022117383651424, 35725846603307344, 35256966362266748, 34715878299424976, 34149349936235456, 33574429040922176, 32996800969570660, 32418306018619932, 31839534132266852, 31260673842081936, 30681785338248732, 30102887830859604, 29523987450320836, 28945086152930508, 28366184562964160, 27787282879634108, 27208381166510844, 26629479443880296, 26050577718215888, 25471675991583344, 24892774264641860, 24313872537601792, 23734970810530260, 23156069083448696, 22577167356363920, 21998265629278132, 21419363902192012, 20840462175105788, 20261560448019528, 19682658720933264, 19103756993846992, 18524855266760716, 17945953539674448, 17367051812588178, 16788150085501904, 16209248358415630, 15630346631329356, 15051444904243082, 14472543177156812, 13893641450070542, 13314739722984268, 12735837995897994, 12156936268811724, 11578034541725452, 10999132814639178, 10420231087552906, 9841329360466632, 9262427633380358, 8683525906294087, 8104624179207815, 7525722452121542, 6946820725035271, 6367918997948996, 5789017270862725, 5210115543776453, 4631213816690180, 4052312089603908, 3473410362517634, 2894508635431363, 2315606908345091, 1736705181258819, 1157803454172545, 578901727086272, 0, -578901727086272, -1157803454172545, -1736705181258819, -2315606908345091, -2894508635431363, -3473410362517634, -4052312089603908, -4631213816690180, -5210115543776453, -5789017270862725, -6367918997948996, -6946820725035271, -7525722452121542, -8104624179207815, -8683525906294087, -9262427633380358, -9841329360466632, -10420231087552906, -10999132814639178, -11578034541725452, -12156936268811722, -12735837995897994, -13314739722984268, -13893641450070542, -14472543177156812, -15051444904243082, -15630346631329356, -16209248358415630, -16788150085501904, -17367051812588178, -17945953539674448, -18524855266760716, -19103756993846992, -19682658720933264, -20261560448019528, -20840462175105788, -21419363902192012, -21998265629278132, -22577167356363920, -23156069083448696, -23734970810530260, -24313872537601792, -24892774264641860, -25471675991583344, -26050577718215888, -26629479443880296, -27208381166510844, -27787282879634108, -28366184562964160, -28945086152930508, -29523987450320836, -30102887830859604, -30681785338248732, -31260673842081936, -31839534132266852, -32418306018619932, -32996800969570660, -33574429040922176, -34149349936235456, -34715878299424976, -35256966362266748, -35725846603307344, -36022117383651424, -36028797018963960, -35745885509244944, -35290364538829416, -34762635746612712, -34209466654048260, -33647905029360048, -33083636228633600, -32518500548307940, -31953087932579928, -31387586913020076, -30822057679811944, -30256519443047880, -29690978333134180, -29125436306368924, -28559893987027644, -27994351574322660, -27428809131824464, -26863266679818984, -26297724224779640, -25732181768772164, -25166639312455752, -24601096856040752, -24035554399594288, -23470011943137788, -22904469486678084, -22338927030217360, -21773384573756308, -21207842117295156, -20642299660833960, -20076757204372764, -19511214747911560, -18945672291450356, -18380129834989152, -17814587378527948, -17249044922066740, -16683502465605536, -16117960009144332, -15552417552683126, -14986875096221924, -14421332639760722, -13855790183299514, -13290247726838310, -12724705270377106, -12159162813915902, -11593620357454694, -11028077900993490, -10462535444532286, -9896992988071082, -9331450531609876, -8765908075148672, -8200365618687466, -7634823162226264, -7069280705765057, -6503738249303854, -5938195792842649, -5372653336381444, -4807110879920239, -4241568423459035, -3676025966997831, -3110483510536626, -2544941054075421, -1979398597614216, -1413856141153012, -848313684691808, -282771228230602};


void poly_compress_c1(uint8_t *dst, const int16_t *src)
{
    const uint32_t levels = 1u << D_C1_BITS;
    for (int i = 0; i < RL_KEM_N; i += 8, dst += D_C1_BITS) {
        uint64_t packed = 0;
        for (int j = 0; j < 8; j++) {
            uint32_t x = (uint32_t)src[i + j];
            uint32_t symbol = ((x * levels + RL_KEM_Q / 2u) / RL_KEM_Q) & (levels - 1u);
            packed |= (uint64_t)symbol << (D_C1_BITS * j);
        }
        for (int j = 0; j < D_C1_BITS; j++) {
            dst[j] = (uint8_t)(packed >> (8 * j));
        }
    }
}

void poly_decompress_c1(int16_t *dst, const uint8_t *src)
{
    const uint32_t levels = 1u << D_C1_BITS;
    for (int i = 0; i < RL_KEM_N; i += 8, src += D_C1_BITS) {
        uint64_t packed = 0;
        for (int j = 0; j < D_C1_BITS; j++) {
            packed |= (uint64_t)src[j] << (8 * j);
        }
        for (int j = 0; j < 8; j++) {
            uint32_t symbol = (uint32_t)(packed >> (D_C1_BITS * j)) & (levels - 1u);
            dst[i + j] = (int16_t)((symbol * RL_KEM_Q + levels / 2u) >> D_C1_BITS);
        }
    }
}

void polyvec_compress_c1(uint8_t *dst, const polarlac_polyvec *src)
{
    for (int k = 0; k < RL_KEM_K; k++) {
        poly_compress_c1(dst + k * C1_POLY_BYTES, src->vec[k].coeffs);
    }
}

void polyvec_decompress_c1(polarlac_polyvec *dst, const uint8_t *src)
{
    for (int k = 0; k < RL_KEM_K; k++) {
        poly_decompress_c1(dst->vec[k].coeffs, src + k * C1_POLY_BYTES);
    }
}

int poly_compress(uint8_t *code_c, const int16_t *c)
{
    /*
     * Fixed zero-selector lossless PK encoding for coefficients in Z_257.
     *
     * Layout:
     *   code_c[0 .. RL_KEM_N-1]
     *       low 8 bits of each coefficient.
     *
     *   code_c[RL_KEM_N .. RL_KEM_N + PK_ZERO_SELECTOR_BYTES - 1]
     *       selector bits for low-zero positions, packed in scan order.
     *
     * This function is intended for canonical modulo-257 polynomials such as
     * public b_ntt and cached secret s_ntt. Avoiding an extra rl_kem_mod_q()
     * call here keeps the encoding path minimal.
     */
    uint8_t *selector = code_c + RL_KEM_N;
    uint16_t candidates = 0;
    uint16_t byte_idx = 0;
    uint8_t bit_pos = 0;

    memset(selector, 0, PK_ZERO_SELECTOR_BYTES);
    for (int i = 0; i < RL_KEM_N; i++) {
        uint8_t low = (uint8_t)c[i];
        code_c[i] = low;

        if (low == 0) {
            if (candidates >= PK_ZERO_SELECTOR_BITS) {
                return -1;
            }
            byte_idx = candidates >> 3;
            bit_pos = candidates & 7U;
            selector[byte_idx] |= (uint8_t)((c[i] >> 8) << bit_pos);
            candidates++;
        }
    }

    return 0;
}

void poly_decompress(int16_t *c, const uint8_t *code_c)
{
    const uint8_t *selector = code_c + RL_KEM_N;
    uint16_t candidates = 0;

    for (int i = 0; i < RL_KEM_N; i++) {
        if (code_c[i] == 0) {
            uint16_t val = (uint16_t)code_c[i];
            if (candidates < PK_ZERO_SELECTOR_BITS) {
                uint16_t byte_idx = candidates >> 3;
                uint8_t bit_pos = candidates & 7U;
                uint16_t sel = (selector[byte_idx] >> bit_pos) & 1U;
                val |= (uint16_t)(sel << 8);
            }
            c[i] = (int16_t)val;
            candidates++;
        } else {
            c[i] = (int16_t)code_c[i];
        }
    }
}

int polyvec_compress(uint8_t *code_c, const polarlac_polyvec *c)
{
    for (int k = 0; k < RL_KEM_K; k++) {
        if (poly_compress(code_c + k * PK_POLY_BYTES, c->vec[k].coeffs) != 0) {
            return -1;
        }
    }
    return 0;
}

void polyvec_decompress(polarlac_polyvec *c, const uint8_t *code_c)
{
    for (int k = 0; k < RL_KEM_K; k++) {
        poly_decompress(c->vec[k].coeffs, code_c + k * PK_POLY_BYTES);
    }
}


void poly_compress_c2(uint8_t *code_c, const int16_t *c, unsigned int d)
{
    uint32_t i;
    uint32_t mask = (1u << d) - 1u;

    for (i = 0; i < RL_KEM_Lv; i++) {
        uint32_t x = (uint32_t)c[i];
        uint32_t y = (x << d) + (RL_KEM_Q >> 1);
        uint32_t t = (uint32_t)(((uint64_t)y * (uint64_t)RECIP_Q) >> RECIP_K);
        code_c[i] = (uint8_t)(t & mask);
    }
}


void poly_decompress_c2(int16_t *c, const uint8_t *code_c, unsigned int d)
{
    uint32_t i;
    uint32_t half = 1u << (d - 1);

    for (i = 0; i < RL_KEM_Lv; i++) {
        c[i] = (uint16_t)((((uint32_t)code_c[i] * (uint32_t)RL_KEM_Q) + half) >> d);
    }
    for (i = RL_KEM_Lv; i < RL_KEM_N; i++) {
        c[i] = 0;
    }
}

// d-bit压缩结果的紧凑打包和对应解包函数
void pack_c2_dbit(uint8_t *dst, const uint8_t *com_c2)
{
    for (int i = 0, j = 0; i < RL_KEM_Lv; i += 8, j += 3) {
        uint32_t t =
            ((uint32_t)(com_c2[i + 0] & 0x07)) |
            ((uint32_t)(com_c2[i + 1] & 0x07) << 3) |
            ((uint32_t)(com_c2[i + 2] & 0x07) << 6) |
            ((uint32_t)(com_c2[i + 3] & 0x07) << 9) |
            ((uint32_t)(com_c2[i + 4] & 0x07) << 12) |
            ((uint32_t)(com_c2[i + 5] & 0x07) << 15) |
            ((uint32_t)(com_c2[i + 6] & 0x07) << 18) |
            ((uint32_t)(com_c2[i + 7] & 0x07) << 21);

        dst[j + 0] = (uint8_t)(t & 0xFF);
        dst[j + 1] = (uint8_t)((t >> 8) & 0xFF);
        dst[j + 2] = (uint8_t)((t >> 16) & 0xFF);
    }
}

void unpack_c2_dbit(uint8_t *com_c2, const uint8_t *src)
{
    for (int i = 0, j = 0; i < RL_KEM_Lv; i += 8, j += 3) {
        uint32_t t = (uint32_t)src[j + 0] |
                     ((uint32_t)src[j + 1] << 8) |
                     ((uint32_t)src[j + 2] << 16);

        com_c2[i + 0] = (uint8_t)(t & 0x07);
        com_c2[i + 1] = (uint8_t)((t >> 3) & 0x07);
        com_c2[i + 2] = (uint8_t)((t >> 6) & 0x07);
        com_c2[i + 3] = (uint8_t)((t >> 9) & 0x07);
        com_c2[i + 4] = (uint8_t)((t >> 12) & 0x07);
        com_c2[i + 5] = (uint8_t)((t >> 15) & 0x07);
        com_c2[i + 6] = (uint8_t)((t >> 18) & 0x07);
        com_c2[i + 7] = (uint8_t)((t >> 21) & 0x07);
    }
}


int poly_mul(int16_t *out, const int16_t *a, const int16_t *s)
{
    int16_t a_ntt[RL_KEM_N];
    int16_t s_ntt[RL_KEM_N];

    memcpy(a_ntt, a, RL_KEM_N * sizeof(int16_t));
    memcpy(s_ntt, s, RL_KEM_N * sizeof(int16_t));

    if (mq_poly_ntt(a_ntt) != 0 ||
        mq_poly_ntt(s_ntt) != 0 ||
        mq_poly_pointwise_mul(out, a_ntt, s_ntt) != 0 ||
        mq_poly_intt(out) != 0) {
        return -1;
    }
    return 0;
}

int poly_mul_with_cached_ntt(int16_t *out, const int16_t *a, const int16_t *s_ntt)
{
    int16_t a_ntt[RL_KEM_N];

    memcpy(a_ntt, a, RL_KEM_N * sizeof(int16_t));

    if (mq_poly_ntt(a_ntt) != 0 ||
        mq_poly_pointwise_mul(out, a_ntt, s_ntt) != 0 ||
        mq_poly_intt(out) != 0) {
        return -1;
    }
    return 0;
}

int poly_mul_add_with_ntt(int16_t *out, const int16_t *a, const int16_t *s, const int16_t *e)
{
    int16_t s_ntt[RL_KEM_N];
    int16_t prod[RL_KEM_N];

    memcpy(s_ntt, s, RL_KEM_N * sizeof(int16_t));

    if (mq_poly_ntt(s_ntt) != 0 ||
        mq_poly_pointwise_mul(prod, a, s_ntt) != 0 ||
        mq_poly_intt(prod) != 0) {
        return -1;
    }

    for (int i = 0; i < RL_KEM_N; i++) {
        out[i] = rl_kem_mod_q((int32_t)prod[i] + e[i]);
    }
    return 0;
}

int poly_mul_add_with_cached_ntt(int16_t *out, const int16_t *a_ntt, const int16_t *b_ntt, const int16_t *e)
{
    int16_t prod[RL_KEM_N];

    if (mq_poly_pointwise_mul(prod, a_ntt, b_ntt) != 0 ||
        mq_poly_intt(prod) != 0) {
        return -1;
    }

    for (int i = 0; i < RL_KEM_N; i++) {
        out[i] = rl_kem_mod_q((int32_t)prod[i] + e[i]);
    }
    return 0;
}

int poly_mul_add(int16_t *out, const int16_t *a, const int16_t *s, const int16_t *e)
{
    int16_t a_ntt[RL_KEM_N];
    int16_t s_ntt[RL_KEM_N];
    int16_t prod[RL_KEM_N];

    memcpy(a_ntt, a, RL_KEM_N * sizeof(int16_t));
    memcpy(s_ntt, s, RL_KEM_N * sizeof(int16_t));

    if (mq_poly_ntt(a_ntt) != 0 ||
        mq_poly_ntt(s_ntt) != 0 ||
        mq_poly_pointwise_mul(prod, a_ntt, s_ntt) != 0 ||
        mq_poly_intt(prod) != 0) {
        return -1;
    }

    for (int i = 0; i < RL_KEM_N; i++) {
        out[i] = rl_kem_mod_q((int32_t)prod[i] + e[i]);
    }
    return 0;
}


/* FOR POLAR */
// #define MAX_RECORDS 100000 // number of tests
// uint64_t polar_enc_cycle[MAX_RECORDS];
// int polar_enc_index = 0;
// uint64_t polar_dec_cycle[MAX_RECORDS];
// int polar_dec_index = 0;


void Encode_m(uint8_t *code_m, uint8_t *m)
{
	/* polar encoding */
    uint8_t u_8_pre[CODE_LEN];
    memset(u_8_pre, 0, CODE_LEN);
    uint8_t byte_pos, bit_pos;
    for(int i = 0; i < MESSAGE_LEN_BYTES; i++)
    {
        byte_pos = data_pos_sorted[8*i+0][0];
        bit_pos = data_pos_sorted[8*i+0][1];
        u_8_pre[byte_pos] |= ((uint8_t)((m[i] >> 0) & 0x01) << bit_pos);

        byte_pos = data_pos_sorted[8*i+1][0];
        bit_pos = data_pos_sorted[8*i+1][1];
        u_8_pre[byte_pos] |= ((uint8_t)((m[i] >> 1) & 0x01) << bit_pos);

        byte_pos = data_pos_sorted[8*i+2][0];
        bit_pos = data_pos_sorted[8*i+2][1];
        u_8_pre[byte_pos] |= ((uint8_t)((m[i] >> 2) & 0x01) << bit_pos);

        byte_pos = data_pos_sorted[8*i+3][0];
        bit_pos = data_pos_sorted[8*i+3][1];
        u_8_pre[byte_pos] |= ((uint8_t)((m[i] >> 3) & 0x01) << bit_pos);

        byte_pos = data_pos_sorted[8*i+4][0];
        bit_pos = data_pos_sorted[8*i+4][1];
        u_8_pre[byte_pos] |= ((uint8_t)((m[i] >> 4) & 0x01) << bit_pos);

        byte_pos = data_pos_sorted[8*i+5][0];
        bit_pos = data_pos_sorted[8*i+5][1];
        u_8_pre[byte_pos] |= ((uint8_t)((m[i] >> 5) & 0x01) << bit_pos);

        byte_pos = data_pos_sorted[8*i+6][0];
        bit_pos = data_pos_sorted[8*i+6][1];
        u_8_pre[byte_pos] |= ((uint8_t)((m[i] >> 6) & 0x01) << bit_pos);

        byte_pos = data_pos_sorted[8*i+7][0];
        bit_pos = data_pos_sorted[8*i+7][1];
        u_8_pre[byte_pos] |= ((uint8_t)((m[i] >> 7) & 0x01) << bit_pos);
    }
    uint64_t u_64[CODE_LEN/8];
    memcpy(u_64, u_8_pre, CODE_LEN);

    // uint64_t polar_enc_start = __rdtsc();
    encode_polar_opt(u_64);
    // uint64_t polar_enc_end = __rdtsc();
    // if (polar_enc_index < MAX_RECORDS) {
    //     polar_enc_cycle[polar_enc_index] = polar_enc_end - polar_enc_start;
    //     polar_enc_index++;
    // }

    uint8_t *u_8_post = (uint8_t *)u_64;
    for(int i = 0; i < CODE_LEN; i++)
    {
        code_m[0] = (u_8_post[i] >> 0) & 0x01;
        code_m[1] = (u_8_post[i] >> 1) & 0x01;
        code_m[2] = (u_8_post[i] >> 2) & 0x01;
        code_m[3] = (u_8_post[i] >> 3) & 0x01;
        code_m[4] = (u_8_post[i] >> 4) & 0x01;
        code_m[5] = (u_8_post[i] >> 5) & 0x01;
        code_m[6] = (u_8_post[i] >> 6) & 0x01;
        code_m[7] = (u_8_post[i] >> 7) & 0x01;

        code_m += 8;
    }
}

void Decode_m(uint8_t *m, int16_t *hatm)
{
    int half_2 = 65; // q/2 /2
    int64_t llr[CODE_LEN*8]; // log-likelihood ratio of the received signal

	// compute llr
	for(int i = 0; i < RL_KEM_Lv; i++)
	{
		int16_t centered = (int16_t)(hatm[i] - half_2);
		if (centered > (RATIO - 1)) {
            centered = (int16_t)(centered - RL_KEM_Q);
		} else if (centered < -RATIO) {
            centered = (int16_t)(centered + RL_KEM_Q);
        }
		llr[i] = llr_table[centered + RATIO - 1]; // 0 is modulated to -q/4, and 1 is modulated to q/4
	}

	// uint64_t polar_dec_start = rl_kem_read_cycles();
	//polar decode to recover m
	decode_polar(m, llr);
	// uint64_t polar_dec_end = rl_kem_read_cycles();
	// if (polar_dec_index < MAX_RECORDS) {
    //     polar_dec_cycle[polar_dec_index] = polar_dec_end - polar_dec_start;
	// 	polar_dec_index++;
    // }
}
/* END FOR POLAR */

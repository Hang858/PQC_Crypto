/*
Copyright (c) 2026 Ying Liu, Yu Zhang, Ziyao Liu.
Organization: State Key Laboratory of Cyberspace Security Defense,Institute of Information Engineering, CAS
              School of Cyber Security, University of Chinese Academy of Sciences
File Description: Implements polynomial compression, encoding, and arithmetic helpers for the reference POLARLAC-128 instance.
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



static const int64_t llr_table[] = {282488501617410, 847465504852232, 1412442508087051, 1977419511321873, 2542396514556694, 3107373517791516, 3672350521026335, 4237327524261156, 4802304527495977, 5367281530730798, 5932258533965619, 6497235537200440, 7062212540435261, 7627189543670082, 8192166546904902, 8757143550139724, 9322120553374544, 9887097556609364, 10452074559844188, 11017051563079008, 11582028566313828, 12147005569548650, 12711982572783468, 13276959576018288, 13841936579253112, 14406913582487932, 14971890585722754, 15536867588957576, 16101844592192396, 16666821595427216, 17231798598662036, 17796775601896856, 18361752605131676, 18926729608366496, 19491706611601320, 20056683614836140, 20621660618070960, 21186637621305780, 21751614624540588, 22316591627775384, 22881568631010116, 23446545634244632, 24011522637478432, 24576499640709840, 25141476643933228, 25706453647129744, 26271430650236240, 26836407653041172, 27401384654835840, 27966361653246064, 28531338640318220, 29096315589407200, 29661292411250444, 30226268806813544, 30791243774316848, 31356213957768728, 31921168114706248, 32486068585584076, 33050789246247596, 33614907993436992, 34177015453114864, 34732442279938032, 35266110697706604, 35733168488122836, 36028797018963940, 36022124062232820, 35713149617929476, 35232745914051000, 34685731582820196, 34116958842534784, 33541505469394672, 32964040808743036, 32385974234617280, 31807727850277204, 31229427779877448, 30651111682963328, 30072790801997788, 29494468492972444, 28916145757666960, 28337822895115744, 27759499994581348, 27181177082708884, 26602854167451976, 26024531251184804, 25446208334616068, 24867885417957312, 24289562501271680, 23711239584578036, 23132916667881996, 22554593751185240, 21976270834488268, 21397947917791236, 20819625001094184, 20241302084397124, 19662979167700064, 19084656251003004, 18506333334305944, 17928010417608880, 17349687500911822, 16771364584214762, 16193041667517700, 15614718750820642, 15036395834123580, 14458072917426518, 13879750000729458, 13301427084032396, 12723104167335336, 12144781250638276, 11566458333941216, 10988135417244154, 10409812500547092, 9831489583850034, 9253166667152972, 8674843750455911, 8096520833758850, 7518197917061788, 6939875000364729, 6361552083667669, 5783229166970608, 5204906250273546, 4626583333576485, 4048260416879425, 3469937500182365, 2891614583485304, 2313291666788243, 1734968750091182, 1156645833394122, 578322916697061, 0, -578322916697061, -1156645833394122, -1734968750091182, -2313291666788243, -2891614583485304, -3469937500182365, -4048260416879425, -4626583333576485, -5204906250273546, -5783229166970608, -6361552083667669, -6939875000364729, -7518197917061788, -8096520833758850, -8674843750455911, -9253166667152972, -9831489583850034, -10409812500547092, -10988135417244154, -11566458333941214, -12144781250638276, -12723104167335336, -13301427084032396, -13879750000729456, -14458072917426518, -15036395834123580, -15614718750820642, -16193041667517700, -16771364584214762, -17349687500911822, -17928010417608880, -18506333334305944, -19084656251003004, -19662979167700064, -20241302084397124, -20819625001094184, -21397947917791236, -21976270834488268, -22554593751185240, -23132916667881996, -23711239584578036, -24289562501271680, -24867885417957312, -25446208334616068, -26024531251184804, -26602854167451976, -27181177082708884, -27759499994581348, -28337822895115744, -28916145757666960, -29494468492972444, -30072790801997788, -30651111682963328, -31229427779877448, -31807727850277204, -32385974234617280, -32964040808743036, -33541505469394672, -34116958842534784, -34685731582820196, -35232745914051000, -35713149617929476, -36022124062232820, -36028797018963940, -35733168488122836, -35266110697706604, -34732442279938032, -34177015453114864, -33614907993436992, -33050789246247596, -32486068585584076, -31921168114706248, -31356213957768728, -30791243774316848, -30226268806813544, -29661292411250444, -29096315589407200, -28531338640318220, -27966361653246064, -27401384654835840, -26836407653041172, -26271430650236240, -25706453647129744, -25141476643933228, -24576499640709840, -24011522637478432, -23446545634244632, -22881568631010116, -22316591627775384, -21751614624540588, -21186637621305780, -20621660618070960, -20056683614836140, -19491706611601320, -18926729608366496, -18361752605131676, -17796775601896856, -17231798598662036, -16666821595427216, -16101844592192396, -15536867588957576, -14971890585722754, -14406913582487932, -13841936579253112, -13276959576018288, -12711982572783468, -12147005569548650, -11582028566313830, -11017051563079008, -10452074559844186, -9887097556609364, -9322120553374544, -8757143550139724, -8192166546904902, -7627189543670082, -7062212540435261, -6497235537200440, -5932258533965619, -5367281530730798, -4802304527495977, -4237327524261156, -3672350521026335, -3107373517791516, -2542396514556694, -1977419511321873, -1412442508087051, -847465504852232, -282488501617410};


void byte_compress(uint8_t *dst, const int16_t *src)
{
    for (int i = 0; i < RL_KEM_N; i++) {
        dst[i] = (uint8_t)src[i];
    }
}
void byte_decompress(int16_t *dst, const uint8_t *src)
{
    for (int i = 0; i < RL_KEM_N; i++) {
        dst[i] = (int16_t)src[i];
    }
}

void polyvec_byte_compress(uint8_t *dst, const polarlac_polyvec *src)
{
    for (int k = 0; k < RL_KEM_K; k++) {
        byte_compress(dst + k * RL_KEM_N, src->vec[k].coeffs);
    }
}

void polyvec_byte_decompress(polarlac_polyvec *dst, const uint8_t *src)
{
    for (int k = 0; k < RL_KEM_K; k++) {
        byte_decompress(dst->vec[k].coeffs, src + k * RL_KEM_N);
    }
}
int poly_compress(uint8_t *code_c, const int16_t *c)
{
    /*
     * Fixed zero-selector lossless PK encoding for RL_KEM_N coefficients in Z_257.
     *
     * Layout:
     *   code_c[0 .. RL_KEM_N-1]
     *       low 8 bits of each coefficient.
     *
     *   code_c[RL_KEM_N .. RL_KEM_N + PK_ZERO_SELECTOR_BYTES - 1]
     *       selector bits for the positions whose low byte is zero, packed in
     *       scan order. A selector bit is 0 for original value 0 and 1 for 256.
     *
     * If the number of low-zero candidates exceeds PK_ZERO_SELECTOR_BITS, the
     * encoder reports overflow and KeyGen resamples b. The coefficient loop
     * uses byte truncation, shifts, and logical operations only; no % or float
     * arithmetic is used on this path.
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
    for (; i < RL_KEM_N; i++) {
        c[i] = 0;
    }
}

//d-bit压缩结果的紧凑打包和对应解包函数
void pack_c2_dbit(uint8_t *dst, const uint8_t *com_c2)
{
    for (int i = 0; i < RL_KEM_Lv / 2; i++) {
        uint8_t lo = (uint8_t)(com_c2[2 * i] & 0x0F);
        uint8_t hi = (uint8_t)(com_c2[2 * i + 1] & 0x0F);
        dst[i] = (uint8_t)(lo | (hi << 4));
    }
}

void unpack_c2_dbit(uint8_t *com_c2, const uint8_t *src)
{
    for (int i = 0; i < RL_KEM_Lv / 2; i++) {
        uint8_t t = src[i];
        com_c2[2 * i] = (uint8_t)(t & 0x0F);
        com_c2[2 * i + 1] = (uint8_t)((t >> 4) & 0x0F);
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

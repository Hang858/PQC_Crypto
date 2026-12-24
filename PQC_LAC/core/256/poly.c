/*
Copyright (c) 2026 Ying Liu, Yu Zhang, Ziyao Liu.
Organization: State Key Laboratory of Cyberspace Security Defense,Institute of Information Engineering, CAS
              School of Cyber Security, University of Chinese Academy of Sciences
File Description: Implements polynomial compression, encoding, and arithmetic helpers for the reference POLARLAC-256 instance.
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
/// @details This constant lets the reference code replace a runtime division by
///          a multiply-and-shift sequence during `c2` compression.
#define RECIP_Q (((1u << RECIP_K) + (RL_KEM_Q / 2u)) / RL_KEM_Q)



static const int64_t llr_table[] = {141051504432878, 423154513298635, 705257522164391, 987360531030148, 1269463539895904, 1551566548761661, 1833669557627417, 2115772566493173, 2397875575358929, 2679978584224686, 2962081593090442, 3244184601956199, 3526287610821956, 3808390619687712, 4090493628553468, 4372596637419224, 4654699646284980, 4936802655150736, 5218905664016494, 5501008672882250, 5783111681748007, 6065214690613762, 6347317699479519, 6629420708345276, 6911523717211032, 7193626726076789, 7475729734942545, 7757832743808302, 8039935752674058, 8322038761539815, 8604141770405570, 8886244779271327, 9168347788137084, 9450450797002840, 9732553805868596, 10014656814734352, 10296759823600108, 10578862832465866, 10860965841331622, 11143068850197376, 11425171859063130, 11707274867928874, 11989377876794586, 12271480885660176, 12553583894525310, 12835686903388746, 13117789912245856, 13399892921079418, 13681995929825254, 13964098938244348, 14246201945446432, 14528304948115560, 14810407933900900, 15092510856799690, 15374613545466806, 15656715361699622, 15938813928427258, 16220900392183912, 16502941781486820, 16784815354596856, 17066064855785688, 17345003511710070, 17615519216216552, 17856995847484980, 18014398509481974, 18011066584180410, 17847000071580286, 17598859589708730, 17321680034599120, 17036077528071612, 16748164176279652, 16459626752566488, 16170921512660454, 15882171198300670, 15593408780969904, 15304643114133964, 15015876574863718, 14727109801361800, 14438342964973330, 14149576111701074, 13860809253895862, 13572042394873640, 13283275535524676, 12994508676087986, 12705741816627746, 12416974957161184, 12128208097692922, 11839441238224204, 11550674378755364, 11261907519286490, 10973140659817610, 10684373800348728, 10395606940879844, 10106840081410958, 9818073221942074, 9529306362473190, 9240539503004304, 8951772643535421, 8663005784066535, 8374238924597651, 8085472065128767, 7796705205659883, 7507938346190998, 7219171486722113, 6930404627253229, 6641637767784343, 6352870908315459, 6064104048846575, 5775337189377691, 5486570329908806, 5197803470439921, 4909036610971037, 4620269751502152, 4331502892033267, 4042736032564384, 3753969173095499, 3465202313626615, 3176435454157730, 2887668594688845, 2598901735219961, 2310134875751076, 2021368016282191, 1732601156813307, 1443834297344422, 1155067437875538, 866300578406654, 577533718937769, 288766859468885, 0, -288766859468885, -577533718937769, -866300578406654, -1155067437875538, -1443834297344422, -1732601156813307, -2021368016282191, -2310134875751076, -2598901735219961, -2887668594688845, -3176435454157730, -3465202313626615, -3753969173095499, -4042736032564384, -4331502892033267, -4620269751502152, -4909036610971037, -5197803470439921, -5486570329908806, -5775337189377691, -6064104048846575, -6352870908315459, -6641637767784343, -6930404627253229, -7219171486722113, -7507938346190998, -7796705205659883, -8085472065128767, -8374238924597651, -8663005784066535, -8951772643535421, -9240539503004304, -9529306362473190, -9818073221942074, -10106840081410958, -10395606940879844, -10684373800348728, -10973140659817610, -11261907519286490, -11550674378755364, -11839441238224204, -12128208097692922, -12416974957161184, -12705741816627746, -12994508676087986, -13283275535524676, -13572042394873640, -13860809253895862, -14149576111701074, -14438342964973330, -14727109801361800, -15015876574863718, -15304643114133964, -15593408780969904, -15882171198300670, -16170921512660454, -16459626752566488, -16748164176279652, -17036077528071612, -17321680034599120, -17598859589708730, -17847000071580286, -18011066584180410, -18014398509481974, -17856995847484980, -17615519216216552, -17345003511710070, -17066064855785688, -16784815354596856, -16502941781486820, -16220900392183912, -15938813928427258, -15656715361699622, -15374613545466806, -15092510856799690, -14810407933900900, -14528304948115560, -14246201945446432, -13964098938244348, -13681995929825254, -13399892921079418, -13117789912245856, -12835686903388746, -12553583894525310, -12271480885660176, -11989377876794586, -11707274867928874, -11425171859063130, -11143068850197376, -10860965841331622, -10578862832465866, -10296759823600108, -10014656814734352, -9732553805868596, -9450450797002840, -9168347788137084, -8886244779271327, -8604141770405570, -8322038761539815, -8039935752674058, -7757832743808302, -7475729734942545, -7193626726076789, -6911523717211031, -6629420708345276, -6347317699479519, -6065214690613762, -5783111681748007, -5501008672882250, -5218905664016494, -4936802655150736, -4654699646284980, -4372596637419224, -4090493628553468, -3808390619687712, -3526287610821956, -3244184601956199, -2962081593090442, -2679978584224686, -2397875575358929, -2115772566493173, -1833669557627417, -1551566548761661, -1269463539895904, -987360531030148, -705257522164391, -423154513298635, -141051504432878};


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

int poly_compress(uint8_t *code_c, int16_t *c)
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
        // uint16_t x = (uint16_t)c[i];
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
                uint8_t  bit_pos = candidates & 7U;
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

int polyvec_compress(uint8_t *code_c, polarlac_polyvec *c)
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


void poly_compress_c2(uint8_t *code_c, int16_t *c, unsigned int d)
{
    uint32_t i;
    uint32_t mask = (1u << d) - 1u;

    for (i = 0; i < RL_KEM_Lv; i++) {
        uint32_t y = ((uint32_t)c[i] << d) + (RL_KEM_Q >> 1);
        uint32_t t = (uint32_t)(((uint64_t)y * (uint64_t)RECIP_Q) >> RECIP_K);
        code_c[i] = (uint8_t)(t & mask);
    }
}


void poly_decompress_c2(int16_t *c, uint8_t *code_c, unsigned int d)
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

//压缩到4bit后的紧凑打包和对应解包函数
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
        com_c2[2 * i]     = (uint8_t)(t & 0x0F);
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

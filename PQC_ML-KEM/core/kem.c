#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "mlkem.h"
#include "indcpa.h"
#include "params.h"
#include "poly_def.h"
#include "symmetric.h"
#include "verify.h"
#include "operator_interface.h"

mlkem_level_t g_curr_level;

/* Re-encrypted ciphertext buffer for decapsulation (avoids heap allocation and large stack frames). */
static uint8_t g_kem_cmp[KYBER_CIPHERTEXTBYTES_MAX] MLKEM_ALIGN4;

/* TS300V 16-bit 7-layer NTT twiddle table for q = 3329 (loaded once in MLKEM_init). */
static const uint32_t MLKEM_NTT_OMEGA[128] = {
    88671561U, 168495627U, 194644890U, 118753044U, 97846741U, 93193614U, 18809119U, 13238474U,
    206965846U, 40764014U, 103351849U, 11927734U, 63046594U, 139397199U, 121571135U, 96208316U,
    37552701U, 131336148U, 17301768U, 25100671U, 163842500U, 95552946U, 113182399U, 209652863U,
    173541976U, 66651129U, 47973084U, 39846496U, 117114619U, 26935707U, 204737588U, 115214046U,
    80151751U, 42730124U, 181996249U, 66520055U, 133433332U, 97715667U, 199691239U, 116983545U,
    33817092U, 217648377U, 197200833U, 174525031U, 112133807U, 142018679U, 8257662U, 96273853U,
    162269612U, 212274343U, 200412146U, 54395710U, 7012459U, 125044596U, 201985034U, 155846986U,
    192088947U, 62981057U, 119342877U, 170658348U, 29360576U, 148375768U, 44368549U, 134612998U,
    145885362U, 28180910U, 36373035U, 55247691U, 136185886U, 57082727U, 101582350U, 6881385U,
    27656614U, 38470219U, 11600049U, 202771478U, 199101406U, 188025653U, 103155238U, 108332661U,
    202050571U, 50987786U, 75957383U, 208538734U, 167250424U, 97191371U, 178719399U, 73335903U,
    113968843U, 42205828U, 161024409U, 22872413U, 27394466U, 21561673U, 207948901U, 213257398U,
    53543729U, 71894089U, 39518811U, 39977570U, 86639914U, 133957628U, 122160968U, 25166208U,
    138545218U, 209259641U, 79824066U, 130680778U, 160893335U, 14418140U, 140380254U, 109446790U,
    140511328U, 117901063U, 134416387U, 52036378U, 119211803U, 162204075U, 161155483U, 31326686U,
    211094677U, 197987277U, 65274852U, 64947167U, 62784446U, 122488653U, 99747314U, 106694236U
};

int32_t MLKEM_init(void) {
    static const op_ntt_cfg_t cfg = {
        MLKEM_NTT_OMEGA,
        128U,
        KYBER_Q,
        KYBER_N,
        7U,
        16U,
        8U
    };
    return OP_ntt_init(&cfg);
}

int32_t MLKEM_crypto_kem_keypair(mlkem_level_t level, uint8_t *pk, uint8_t *sk) {
    uint8_t coins[2 * KYBER_SYMBYTES] MLKEM_ALIGN4;

    g_curr_level = level;
    OP_trng(coins, 2 * KYBER_SYMBYTES);
    indcpa_keypair_derand(pk, sk, coins);
    memcpy(sk + KYBER_INDCPA_SECRETKEYBYTES, pk, KYBER_PUBLICKEYBYTES);
    hash_h(sk + KYBER_SECRETKEYBYTES - 2 * KYBER_SYMBYTES, pk, KYBER_PUBLICKEYBYTES);
    memcpy(sk + KYBER_SECRETKEYBYTES - KYBER_SYMBYTES, coins + KYBER_SYMBYTES, KYBER_SYMBYTES);

    verify_zeroize(coins, sizeof(coins));
    return 0;
}

int32_t MLKEM_crypto_kem_enc(mlkem_level_t level,
                             uint8_t *ct,
                             uint8_t *ss,
                             const uint8_t *pk) {
    uint8_t coins[2 * KYBER_SYMBYTES] MLKEM_ALIGN4;
    uint8_t kr[2 * KYBER_SYMBYTES] MLKEM_ALIGN4;

    g_curr_level = level;
    OP_trng(coins, KYBER_SYMBYTES);
    hash_h(coins + KYBER_SYMBYTES, pk, KYBER_PUBLICKEYBYTES);
    hash_g(kr, coins, 2 * KYBER_SYMBYTES);
    indcpa_enc(ct, coins, pk, kr + KYBER_SYMBYTES);
    memcpy(ss, kr, KYBER_SYMBYTES);

    verify_zeroize(coins, sizeof(coins));
    verify_zeroize(kr, sizeof(kr));
    return 0;
}

int32_t MLKEM_crypto_kem_dec(mlkem_level_t level,
                             uint8_t *ss,
                             const uint8_t *ct,
                             const uint8_t *sk) {
    uint8_t buf[2 * KYBER_SYMBYTES] MLKEM_ALIGN4;
    uint8_t kr[2 * KYBER_SYMBYTES] MLKEM_ALIGN4;
    const uint8_t *pk;
    size_t ct_bytes;
    int fail;

    g_curr_level = level;
    pk = sk + KYBER_INDCPA_SECRETKEYBYTES;
    ct_bytes = KYBER_CIPHERTEXTBYTES;

    indcpa_dec(buf, ct, sk);
    memcpy(buf + KYBER_SYMBYTES, sk + KYBER_SECRETKEYBYTES - 2 * KYBER_SYMBYTES, KYBER_SYMBYTES);
    hash_g(kr, buf, 2 * KYBER_SYMBYTES);

    indcpa_enc(g_kem_cmp, buf, pk, kr + KYBER_SYMBYTES);
    fail = verify(ct, g_kem_cmp, ct_bytes);
    rkprf(ss, sk + KYBER_SECRETKEYBYTES - KYBER_SYMBYTES, ct);

    /* verify() returns 0 on match and 1 on mismatch; (1 - fail) selects kr iff equal. */
    cmov(ss, kr, KYBER_SYMBYTES, (uint8_t)(1 - fail));

    verify_zeroize(buf, sizeof(buf));
    verify_zeroize(kr, sizeof(kr));
    verify_zeroize(g_kem_cmp, ct_bytes);
    return 0;
}

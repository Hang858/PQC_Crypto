#include <stdio.h>
#include "api.h"
#include "rand.h"
#include "fips202.h"
#include "operator_interface.h"
#include "memops.h"
#include "malloc.h"
//generate keypair
int32_t crypto_kem_keypair(unsigned char *pk, unsigned char *sk)
{
	//call the key generation algorithm of pke
	if (crypto_encrypt_keypair(pk, sk) != 0) return -1;
	const polarlac_params_t *p = polarlac_current_params();
	// random_bytes(sk+SK_PART_LEN+PK_LEN+HASHLEN,MESSAGE_LEN);
	if (OP_trng(sk + p->sk_part_len + p->pk_len + HASHLEN, p->message_len) != OP_SUCCESS) return -1;
	return 0;
}
int32_t crypto_kem_enc( unsigned char *ct, unsigned char *ss, const unsigned char *pk)
{
	return kem_enc_fo(pk,ss,ct);
}
int32_t crypto_kem_dec( unsigned char *ss, const unsigned char *ct, const unsigned char *sk)
{
	const unsigned char *pk;
	pk = sk + polarlac_current_params()->sk_part_len;
	kem_dec_fo(pk,sk,ct,ss);
	return 0;
}
// fo encryption for cca security 
int32_t kem_enc_fo(const unsigned char *pk, unsigned char *k, unsigned char *c)
{
	const polarlac_params_t *p = polarlac_current_params();
	unsigned char *buf = my_malloc(p->message_len + p->cipher_len);
	unsigned char *seed = my_malloc(p->seed_len);
	uint64_t clen;

	//check parameter
	if(pk==NULL || k==NULL || c==NULL)
	{
		my_free(buf);
		my_free(seed);
		return -1;
	}
	if (buf == NULL || seed == NULL) {
		my_free(buf);
		my_free(seed);
		return -1;
	}

	//generate random message m, stored in buf
	// random_bytes(buf,MESSAGE_LEN);
	if (OP_trng(buf, p->message_len) != OP_SUCCESS) {
		my_free(buf);
		my_free(seed);
		return -1;
	}
	//compute seed=hash(m|pk), add pk for multi key attack protection
	memcpy(buf + p->message_len, pk, p->pk_len);
	// sha3_256(seed,seed_buf,MESSAGE_LEN+SEED_LEN);
	OP_hash(5, 0, 32, buf, p->message_len + p->pk_len, 0, seed);
	//encrypt m with seed
	original_pke_enc_seed(pk, buf, p->message_len, c, &clen, seed);

	//compute k=hash(m|c)
	memcpy(buf + p->message_len, c, p->cipher_len);
	// sha3_256(k,buf,MESSAGE_LEN+CIPHER_LEN);
	OP_hash(5, 0, 32, buf, p->message_len + p->cipher_len, 0, k);

	my_free(buf);
	my_free(seed);
	return 0;
}

// fo encryption for cca security with seed
int32_t kem_enc_fo_seed(const unsigned char *pk, unsigned char *k, unsigned char *c, unsigned char *seed)
{
	const polarlac_params_t *p = polarlac_current_params();
	unsigned char *buf = my_malloc(p->message_len + p->cipher_len);
	unsigned char *local_seed = my_malloc(p->seed_len);
	uint64_t clen;


	//check parameter
	if(pk==NULL || k==NULL || c==NULL)
	{
		my_free(buf);
		my_free(local_seed);
		return -1;
	}
	if (buf == NULL || local_seed == NULL) {
		my_free(buf);
		my_free(local_seed);
		return -1;
	}

	//generate random message m, stored in buf
	OP_hash(OP_ALG_SHAKE256, OP_MODE_NORMAL, p->message_len,
		seed, p->seed_len, 0, buf);
	//compute loacal_seed=hash(m|pk), add pk for multi key attack protection
	memcpy(buf + p->message_len, pk, p->pk_len);
	// sha3_256(local_seed,seed_buf,MESSAGE_LEN+SEED_LEN);
	OP_hash(5, 0, 32, buf, p->message_len + p->pk_len, 0, local_seed);
	//encrypt m with local_seed
	original_pke_enc_seed(pk, buf, p->message_len, c, &clen, local_seed);

	//compute k=hash(m|c)
	memcpy(buf + p->message_len, c, p->cipher_len);
	// sha3_256(k,buf,MESSAGE_LEN+CIPHER_LEN);
	OP_hash(5, 0, 32, buf, p->message_len + p->cipher_len, 0, k);

	my_free(buf);
	my_free(local_seed);
	return 0;
}

// decrypt of fo mode
int32_t kem_dec_fo(const unsigned char *pk, const unsigned char *sk, const unsigned char *c, unsigned char *k)
{
	const polarlac_params_t *p = polarlac_current_params();
	unsigned char *buf = my_malloc(p->message_len + p->cipher_len);
	unsigned char *seed = my_malloc(p->seed_len);
	uint64_t mlen,clen;
	unsigned char *c_v = my_malloc(p->cipher_len);

	//check parameter
	if(pk==NULL || sk==NULL || k==NULL || c==NULL)
	{
		my_free(buf);
		my_free(seed);
		my_free(c_v);
		return -1;
	}
	if (buf == NULL || seed == NULL || c_v == NULL) {
		my_free(buf);
		my_free(seed);
		my_free(c_v);
		return -1;
	}

	//compute m from c
	original_pke_dec(sk, c, p->cipher_len, buf, &mlen);
	//compte k=hash(m|c)
	memcpy(buf + p->message_len, c, p->cipher_len);
	// sha3_256(k,buf,MESSAGE_LEN+CIPHER_LEN);
	OP_hash(5, 0, 32, buf, p->message_len + p->cipher_len, 0, k);
	//re-encryption with seed=hash(m|pk), add pk for multi key attack protection
	memcpy(buf + p->message_len, pk, p->pk_len);
	// sha3_256(seed,seed_buf,MESSAGE_LEN+SEED_LEN);
	OP_hash(5, 0, 32, buf, p->message_len + p->pk_len, 0, seed);
	original_pke_enc_seed(pk, buf, p->message_len, c_v, &clen, seed);

	//verify
	if(memcmp(c, c_v, p->cipher_len) != 0)
	{
		//k=hash(hash(sk)|c)
		// sha3_256(buf,sk,SK_LEN);
		OP_hash(5, 0, 32, sk, p->sk_len, 0, buf);
		memcpy(buf + p->message_len, c, p->cipher_len);
		// sha3_256(k,buf,MESSAGE_LEN+CIPHER_LEN);
		OP_hash(5, 0, 32, buf, p->message_len + p->cipher_len, 0, k);
	}

	my_free(buf);
	my_free(seed);
	my_free(c_v);
	return 0;
}


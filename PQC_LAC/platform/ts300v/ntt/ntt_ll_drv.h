#ifndef _NTT_LL_DRV_H_
#define _NTT_LL_DRV_H_

#include <stdint.h>

/* Initialize the NTT module with twiddle roots, modulus q, and NTTMR configuration. */
int32_t ntt_init(uint32_t const *omega, uint32_t omega_length, uint32_t mod_q, int32_t mr_value);

int32_t ntt_set_opa(void const *opa, uint32_t ram_off, uint32_t length);
int32_t ntt_set_opb(void const *opb, uint32_t ram_off, uint32_t length);
int32_t ntt_set_res_addr(uint32_t ram_off);
int32_t ntt_read_res(void *res, uint32_t ram_off, uint32_t length);

int32_t ntt_op(uint32_t mode);

/* Async launch/wait and 16-bit polynomial (256 x int16_t = 512 B) transfer helpers.
 * Rule: do not access NTT_RAM1 (CPU or DMA) between ntt_start_op() and ntt_wait_done(). */
int32_t ntt_start_op(uint32_t mode, uint32_t opa_off, uint32_t opb_off, uint32_t res_off);
int32_t ntt_wait_done(void);
int32_t ntt_write_poly16(uint32_t ram_off, const int16_t *src);
int32_t ntt_read_poly16(int16_t *dst, uint32_t ram_off);
void ntt_clear_ram1(uint32_t num_bytes);

#endif /* _NTT_LL_DRV_H_ */

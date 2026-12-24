/* Host model for the seven-stage TS300V adapter. No MMIO or DMA emulation. */
#include <assert.h>
#include <string.h>
#include "ntt_ll_drv.h"
#include "ntt_reg.h"

static int16_t slots[6][256];
static int z[128], q, busy;

static int mod(int x) { return (x % q + q) % q; }

int32_t ntt_init(const uint32_t *roots, uint32_t count, uint32_t modulus, int32_t mode)
{
    assert(count == 128 && mode == (NTTMR_LOOP_7 | NTTMR_SEL_16BIT | NTTMR_COENUM_256));
    q = modulus;
    int inv_r = q == 257 ? 1 : 9;
    for (int i = 0; i < 128; i++) {
        assert((roots[i] >> 16) == (roots[i] & 65535));
        z[i] = mod((roots[i] >> 16) * inv_r);
    }
    assert(z[0] == 65536 % q);
    return 0;
}

static int16_t *slot(unsigned off)
{
    assert(!busy && off % 512 == 0 && off < sizeof slots);
    return slots[off / 512];
}

int32_t ntt_write_poly16(uint32_t off, const int16_t *p) { memcpy(slot(off), p, 512); return 0; }
int32_t ntt_read_poly16(int16_t *p, uint32_t off) { memcpy(p, slot(off), 512); return 0; }
int32_t ntt_wait_done(void) { assert(busy); busy = 0; return 0; }
void ntt_clear_ram1(uint32_t n) { assert(!busy && n <= sizeof slots); memset(slots, 0, n); }

int32_t ntt_start_op(uint32_t op, uint32_t x, uint32_t y, uint32_t res)
{
    int16_t *a = slot(x), *b = slot(y), *r = slot(res);
    busy = 1;
    if (op == NTTMR_MODE_PWM7) {
        for (int i = 0; i < 256; i += 2) {
            int t = z[64 + i / 4] * (i & 2 ? -1 : 1);
            r[i] = mod(a[i]*b[i] + t*a[i+1]*b[i+1]);
            r[i+1] = mod(a[i]*b[i+1] + a[i+1]*b[i]);
        }
        return 0;
    }
    assert(op == NTTMR_MODE_NTT || op == NTTMR_MODE_INTT);
    memcpy(r, a, 512);
    int inverse = op == NTTMR_MODE_INTT;
    int k = inverse ? 127 : 1;
    for (int stage = 0; stage < 7; stage++) {
        int step = inverse ? 2 << stage : 128 >> stage;
        for (int i = 0; i < 256; i += 2 * step) {
            int t = inverse ? -z[k--] : z[k++];
            for (int j = i; j < i + step; j++) {
                int u = r[j], v = r[j+step];
                r[j] = mod(u + (inverse ? v : v*t));
                r[j+step] = mod(inverse ? (u-v)*t : u-v*t);
            }
        }
    }
    if (inverse)
        for (int j = 0; j < 256; j++) r[j] = mod(-r[j] * ((q-1)/128));
    return 0;
}

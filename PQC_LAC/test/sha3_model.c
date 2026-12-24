/* Exercise the real SCDR packing and streaming code against a software sponge. */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "sha3.h"
#define OP_hash model_hash
#define OP_hash_init model_init
#define OP_hash_absorb model_absorb
#define OP_hash_squeeze model_squeeze
#include "../platform/pc/op_hash.c"

static uint64_t state[OP_STATE_SIZE_SHA3 / 8];
static uint8_t buf[168], alg;
static uint32_t len, pos, rate, status;

static void squeeze(void)
{
    assert(!model_squeeze(alg, state, sizeof state, buf, rate));
    pos = 0;
    status = SCSR_DONE;
}

void sha3_reg_write(uint32_t off, uint32_t w)
{
    switch (off) {
    case SCSR_OFFSET: status = w; break;
    case SCMR_OFFSET:
        assert(w == SCMR_SHAKE128 || w == SCMR_SHAKE256);
        alg = w == SCMR_SHAKE128 ? OP_ALG_SHAKE128 : OP_ALG_SHAKE256;
        rate = w == SCMR_SHAKE128 ? 168 : 136;
        assert(!model_init(alg, state, sizeof state));
        break;
    case SCLEN_OFFSET: assert(w <= rate); len = w; break;
    case SCCR_OFFSET:
        if (w == SCCR_AE_SHAKE) { assert(pos == rate); squeeze(); }
        else { assert(w == SCCR_AE); pos = 0; if (!len) squeeze(); }
        break;
    case SCDR_OFFSET:
        assert(pos < len);
        memcpy(buf + pos, &w, 4);
        pos += 4;
        if (pos >= len) {
            assert(!model_absorb(alg, state, sizeof state, buf, len));
            if (len == rate) status = SCSR_LOOP_DONE;
            else squeeze();
        }
        break;
    case SCCFG_OFFSET: case SCIER_OFFSET: break;
    default: assert(0);
    }
}
int32_t sha3_reg_read(uint32_t off)
{
    if (off == SCSR_OFFSET) return status;
    if (off == SCCFG_OFFSET) return 0;
    assert(off == SCDR_OFFSET && pos < rate);
    int32_t word;
    memcpy(&word, buf + pos, 4);
    pos += 4;
    return word;
}

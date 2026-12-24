/* Run twice against the same public API, with independently linked backends. */
#include "polarlac.h"
#include <stddef.h>
#include <stdint.h>

int legacy_sizes(int level, size_t sizes[4])
{
    const polarlac_params_t *p = polarlac_get_params(level);
    if (!p) return -1;
    sizes[0] = p->public_key_bytes;
    sizes[1] = p->secret_key_bytes;
    sizes[2] = p->ciphertext_bytes;
    sizes[3] = p->session_bytes;
    return 0;
}

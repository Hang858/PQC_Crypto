#include "drng.h"
#include "operator_interface.h"

DRNG_ctx drng_algorithm;

int32_t OP_trng(void *out, int32_t len)
{
    if (!out || len < 0) return OP_FAILURE;
    return get_random_number(&drng_algorithm, out, 8ULL * len);
}

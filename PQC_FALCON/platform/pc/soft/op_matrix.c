#include <stdint.h>
#include <string.h>
#include "operator_interface.h"

int OP_matrix_mul_8x8(uint16_t z_out[8][8], const uint16_t x_in[8][8], const uint16_t y_in[8][8], uint16_t q)
{
    uint16_t result[8][8];
    uint16_t mask;
    if (z_out == NULL || x_in == NULL || y_in == NULL ||
        (q != 0 && (q & (uint16_t)(q - 1u)) != 0)) return OP_FAILURE;
    mask = (uint16_t)(q - 1u);
    for (unsigned i = 0; i < 8; i++) {
        for (unsigned j = 0; j < 8; j++) {
            uint32_t sum = 0;
            for (unsigned k = 0; k < 8; k++) {
                sum += (uint32_t)x_in[i][k] * (uint32_t)y_in[k][j];
            }
            /* Unsigned wrap preserves the low 16 bits and every supported modulus. */
            result[i][j] = (uint16_t)(sum & mask);
        }
    }
    memcpy(z_out, result, sizeof result);
    return OP_SUCCESS;
}

/********************************************************************************************
* FrodoKEM: Learning with Errors Key Encapsulation
*
* Abstract: noise sampling functions (constant-time register-resident CDF comparison)
*********************************************************************************************/

#include "frodo_macrify.h"

void frodo_sample_n(uint16_t *s, const size_t n)
{ // Fills vector s with n samples from the noise distribution which requires 16 bits to sample.
  // The distribution is specified by its CDF.
  // Input: pseudo-random values (2*n bytes) passed in s. The input is overwritten by the output.
    const uint16_t *cdf = CDF_TABLE;
    const unsigned int len = (unsigned int)(CDF_TABLE_LEN - 1);

    if (len == 12U) {
        /* FrodoKEM-640: keep all 12 CDF thresholds in registers (zero per-sample table loads). */
        const uint32_t c0 = cdf[0],  c1 = cdf[1],  c2 = cdf[2],  c3 = cdf[3];
        const uint32_t c4 = cdf[4],  c5 = cdf[5],  c6 = cdf[6],  c7 = cdf[7];
        const uint32_t c8 = cdf[8],  c9 = cdf[9],  c10 = cdf[10], c11 = cdf[11];
        for (size_t i = 0; i < n; ++i) {
            uint32_t v = s[i];
            uint32_t prnd = v >> 1;
            uint32_t sign = v & 1U;
            uint32_t sample = (uint32_t)(c0 < prnd) + (uint32_t)(c1 < prnd) +
                              (uint32_t)(c2 < prnd) + (uint32_t)(c3 < prnd) +
                              (uint32_t)(c4 < prnd) + (uint32_t)(c5 < prnd) +
                              (uint32_t)(c6 < prnd) + (uint32_t)(c7 < prnd) +
                              (uint32_t)(c8 < prnd) + (uint32_t)(c9 < prnd) +
                              (uint32_t)(c10 < prnd) + (uint32_t)(c11 < prnd);
            s[i] = (uint16_t)(((0U - sign) ^ sample) + sign);
        }
        return;
    }

    if (len == 10U) {
        /* FrodoKEM-976: keep all 10 CDF thresholds in registers. */
        const uint32_t c0 = cdf[0], c1 = cdf[1], c2 = cdf[2], c3 = cdf[3], c4 = cdf[4];
        const uint32_t c5 = cdf[5], c6 = cdf[6], c7 = cdf[7], c8 = cdf[8], c9 = cdf[9];
        for (size_t i = 0; i < n; ++i) {
            uint32_t v = s[i];
            uint32_t prnd = v >> 1;
            uint32_t sign = v & 1U;
            uint32_t sample = (uint32_t)(c0 < prnd) + (uint32_t)(c1 < prnd) +
                              (uint32_t)(c2 < prnd) + (uint32_t)(c3 < prnd) +
                              (uint32_t)(c4 < prnd) + (uint32_t)(c5 < prnd) +
                              (uint32_t)(c6 < prnd) + (uint32_t)(c7 < prnd) +
                              (uint32_t)(c8 < prnd) + (uint32_t)(c9 < prnd);
            s[i] = (uint16_t)(((0U - sign) ^ sample) + sign);
        }
        return;
    }

    if (len == 6U) {
        /* FrodoKEM-1344: keep all 6 CDF thresholds in registers. */
        const uint32_t c0 = cdf[0], c1 = cdf[1], c2 = cdf[2];
        const uint32_t c3 = cdf[3], c4 = cdf[4], c5 = cdf[5];
        for (size_t i = 0; i < n; ++i) {
            uint32_t v = s[i];
            uint32_t prnd = v >> 1;
            uint32_t sign = v & 1U;
            uint32_t sample = (uint32_t)(c0 < prnd) + (uint32_t)(c1 < prnd) +
                              (uint32_t)(c2 < prnd) + (uint32_t)(c3 < prnd) +
                              (uint32_t)(c4 < prnd) + (uint32_t)(c5 < prnd);
            s[i] = (uint16_t)(((0U - sign) ^ sample) + sign);
        }
        return;
    }

    for (size_t i = 0; i < n; ++i) {
        uint16_t sample = 0;
        uint16_t prnd = s[i] >> 1;
        uint16_t sign = s[i] & 0x1;
        for (unsigned int j = 0; j < len; j++) {
            sample += (uint16_t)(cdf[j] - prnd) >> 15;
        }
        s[i] = (uint16_t)(((-sign) ^ sample) + sign);
    }
}

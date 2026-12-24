#ifndef LAC_TS300V_NTT_H
#define LAC_TS300V_NTT_H
#include <stdint.h>
int lac_load_lane(unsigned slot, const int32_t *in);
int lac_start_product(unsigned slot);
int lac_finish_product(int32_t *out);
#endif

#ifndef _MLKEM_CONFIG_H_
#define _MLKEM_CONFIG_H_

#define NTT_HARDWARE_IMPL
#define SHA3_HARDWARE_IMPL

#ifndef ENABLE_HEAP_TEST
#define ENABLE_HEAP_TEST     0  /* Enable test functions for heap statistics */
#endif
#ifndef INIT_HEAP_MEMORY
#define INIT_HEAP_MEMORY     0  /* Clear heap memory on initialization */
#endif

#endif

#ifndef _MLDSA_CONFIG_H_
#define _MLDSA_CONFIG_H_

#define NTT_HARDWARE_IMPL
#define SHA3_HARDWARE_IMPL
/* 默认启用 NTT 4 字突发 DMA；编译时传入 -DNTT_USE_DMA=0 可切回 PIO */
#ifndef NTT_USE_DMA
#define NTT_USE_DMA 1
#endif

#define ENABLE_HEAP_TEST     	0  // Enable test functions for heap statistics
#define INIT_HEAP_MEMORY 		0  // Clear heap memory on initialization

#ifndef ENABLE_PERFORM_TEST
#define ENABLE_PERFORM_TEST		0
#endif

#endif

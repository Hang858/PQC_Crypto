#ifndef _MY_CONFIG_H_
#define _MY_CONFIG_H_

/* [核验说明] 默认同时启用 TS300V 硬件 SHA3 与 8x8 硬件矩阵乘加速，
 * 允许命令行通过 -D 覆盖或通过 -DDISABLE_MAT_HARDWARE_IMPL / -DDISABLE_SHA3_HARDWARE_IMPL 回退软件对照。 */
#if !defined(SHA3_HARDWARE_IMPL) && !defined(DISABLE_SHA3_HARDWARE_IMPL)
#define SHA3_HARDWARE_IMPL
#endif

#if !defined(MAT_HARDWARE_IMPL) && !defined(DISABLE_MAT_HARDWARE_IMPL)
#define MAT_HARDWARE_IMPL
#endif

#ifndef ENABLE_LOGGING
#define ENABLE_LOGGING          0  // Enable logging functions
#endif

#ifndef UART_LOGGING
#define UART_LOGGING            1  // Enable UART logging functions
#endif

#ifndef ENABLE_HEAP_TEST
#define ENABLE_HEAP_TEST        0  // Enable test functions for heap statistics
#endif

#ifndef INIT_HEAP_MEMORY
#define INIT_HEAP_MEMORY        0  // Clear heap memory on initialization
#endif

#ifndef ENABLE_PERFORM_TEST
#define ENABLE_PERFORM_TEST     0
#endif

#endif

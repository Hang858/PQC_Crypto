#ifndef _MY_CONFIG_H_
#define _MY_CONFIG_H_

#if !defined(SHA3_HARDWARE_IMPL) && !defined(DISABLE_SHA3_HARDWARE_IMPL)
#define SHA3_HARDWARE_IMPL
#endif

#if !defined(MAT_HARDWARE_IMPL) && !defined(DISABLE_MAT_HARDWARE_IMPL)
#define MAT_HARDWARE_IMPL
#endif

#ifndef SCLOUDPLUS_USE_CUSTOM_HEAP
#define SCLOUDPLUS_USE_CUSTOM_HEAP 1
#endif

#ifndef ENABLE_HEAP_TEST
#define ENABLE_HEAP_TEST 0
#endif

#endif

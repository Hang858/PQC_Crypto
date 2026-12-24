#ifndef SCLOUDPLUS_MALLOC_H
#define SCLOUDPLUS_MALLOC_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#if defined(__has_include)
#if __has_include("my_config.h")
#include "my_config.h"
#endif
#endif

#ifndef ENABLE_HEAP_TEST
#define ENABLE_HEAP_TEST 0
#endif

#if defined(SCLOUDPLUS_USE_CUSTOM_HEAP)

#ifdef malloc
#undef malloc
#endif
#ifdef free
#undef free
#endif
#ifdef calloc
#undef calloc
#endif
#ifdef realloc
#undef realloc
#endif

#ifndef HEAP_SIZE
#if defined(USE_UART_MAIN) && (USE_UART_MAIN == 1)
#define HEAP_SIZE (68 * 1024)
#else
#define HEAP_SIZE (184 * 1024)
#endif
#endif

void *my_malloc(size_t size);
void *my_calloc(size_t nmemb, size_t size);
void my_free(void *ptr);

#define malloc(size)        my_malloc(size)
#define calloc(nmemb, size) my_calloc(nmemb, size)
#define free(ptr)           my_free(ptr)

#if ENABLE_HEAP_TEST
size_t get_total_free_memory(void);
size_t get_total_allocated_memory(void);
uint32_t get_total_block_count(void);
void reset_max_heap_usage(void);
size_t get_max_heap_usage(void);
#else
#define reset_max_heap_usage() ((void)0)
#define get_max_heap_usage()   ((size_t)0)
#endif

#else /* System stdlib malloc (PC) */

#define reset_max_heap_usage() ((void)0)
#define get_max_heap_usage()   ((size_t)0)

#endif

#endif

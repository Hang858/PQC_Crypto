#ifndef MALLOC_H
#define MALLOC_H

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

// Clear any existing malloc/free/calloc definitions from system headers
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

// Define heap memory size (simulated heap)
#ifndef HEAP_SIZE
#if defined(USE_UART_MAIN) && (USE_UART_MAIN == 1)
#define HEAP_SIZE (68 * 1024)   // 68 KB alongside 128 KB UART RX/TX buffers inside 200 KB RAM
#else
#define HEAP_SIZE (184 * 1024)  // 184 KB fits inside 200 KB RAM with 2 KB stack for all 3 levels
#endif
#endif

/**
 * Custom malloc implementation
 * @param size requested allocation size in bytes
 * @return pointer to allocated memory, or NULL on failure
 */
void* my_malloc(size_t size);
#define malloc(size)    my_malloc(size)

/**
 * Custom calloc implementation
 * @param nmemb number of elements
 * @param size size of each element in bytes
 * @return pointer to allocated memory, or NULL on failure
 */
void* my_calloc(size_t nmemb, size_t size);
#define calloc(nmemb, size)    my_calloc(nmemb, size)

/**
 * Custom free implementation
 * @param ptr pointer to previously allocated memory
 */
void my_free(void* ptr);
#define free(ptr)      my_free(ptr)

#if ENABLE_HEAP_TEST
size_t get_total_free_memory(void);
size_t get_total_allocated_memory(void);
uint32_t get_total_block_count(void);
void reset_max_heap_usage(void);
size_t get_max_heap_usage(void);
#else
#define reset_max_heap_usage() ((void)0)
#define get_max_heap_usage() ((size_t)0)
#endif // ENABLE_HEAP_TEST

#endif // MALLOC_H

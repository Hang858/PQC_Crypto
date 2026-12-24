#ifndef MALLOC_H
#define MALLOC_H

#define USE_SYSTEM_STDLIB 
#ifndef USE_SYSTEM_STDLIB

#include <stdint.h>
#include <stdlib.h>
#include "mlkem.h"
#include "config.h"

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
#if ENABLE_MLKEM_1024
#define HEAP_SIZE (1024 * 20)  // 150 KB heap size
#elif ENABLE_MLKEM_768
#define HEAP_SIZE (1024 * 16)  // 100 KB heap size
#else
#define HEAP_SIZE (1024 * 12)  // 16 KB heap size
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


#endif
#endif // MALLOC_H

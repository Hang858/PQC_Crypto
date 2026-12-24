#ifndef MALLOC_H
#define MALLOC_H

#include <stdint.h>
#include <stdlib.h>
#include "mldsa.h"
#include "config.h"

/* Default to system stdlib malloc/free (newlib-nano _sbrk on TS300V) so no fixed
 * 40-80 KB static heap array is pinned in .bss. Define USE_LEGACY_STATIC_HEAP to
 * revert to the original static pool allocator. */
#ifndef USE_LEGACY_STATIC_HEAP
#ifndef USE_SYSTEM_STDLIB
#define USE_SYSTEM_STDLIB 1
#endif
#endif

#if defined(USE_SYSTEM_STDLIB) && USE_SYSTEM_STDLIB

#if ENABLE_HEAP_TEST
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
void *my_malloc(size_t size);
void *my_calloc(size_t nmemb, size_t size);
void my_free(void *ptr);
#define malloc(size)         my_malloc(size)
#define calloc(nmemb, size)  my_calloc(nmemb, size)
#define free(ptr)            my_free(ptr)
size_t get_total_allocated_memory(void);
void reset_max_heap_usage(void);
size_t get_max_heap_usage(void);
#else
#define reset_max_heap_usage() ((void)0)
#define get_max_heap_usage()   ((size_t)0)
#endif

#else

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

#if ENABLE_MLDSA_87
#define HEAP_SIZE (1024 * 80)
#elif ENABLE_MLDSA_65
#define HEAP_SIZE (1024 * 54)
#else
#define HEAP_SIZE (1024 * 40)
#endif

void *my_malloc(size_t size);
#define malloc(size)        my_malloc(size)

void *my_calloc(size_t nmemb, size_t size);
#define calloc(nmemb, size) my_calloc(nmemb, size)

void my_free(void *ptr);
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

#endif /* USE_SYSTEM_STDLIB */

#endif /* MALLOC_H */

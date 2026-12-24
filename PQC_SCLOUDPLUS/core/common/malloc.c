#include "malloc.h"

#if defined(SCLOUDPLUS_USE_CUSTOM_HEAP)

#include <stdint.h>
#include <stddef.h>

#define ALIGN_UP(size) (((size) + (sizeof(size_t) - 1u)) & ~(sizeof(size_t) - 1u))

typedef struct {
    size_t size;
    uint32_t is_free;
} BlockMeta;

static size_t heap[HEAP_SIZE / sizeof(size_t)];
static BlockMeta *heap_start = NULL;
static uint8_t initialized = 0;

static void init_heap(void)
{
    if (initialized) {
        return;
    }
    heap_start = (BlockMeta *)heap;
    heap_start->size = HEAP_SIZE - sizeof(BlockMeta);
    heap_start->is_free = 1u;
    initialized = 1u;
}

static void *get_data_ptr(BlockMeta *meta)
{
    return (void *)(meta + 1);
}

static BlockMeta *get_meta_ptr(void *ptr)
{
    if (ptr == NULL) {
        return NULL;
    }
    return ((BlockMeta *)ptr) - 1;
}

#if ENABLE_HEAP_TEST
static size_t max_heap_usage = 0;

static void update_max_heap_usage(void)
{
    size_t current_allocated = 0;
    BlockMeta *curr = heap_start;
    uint8_t *heap_end = (uint8_t *)heap + HEAP_SIZE;

    while ((uint8_t *)curr < heap_end) {
        if (!curr->is_free) {
            current_allocated += curr->size;
        }
        uint8_t *next_ptr = (uint8_t *)curr + sizeof(BlockMeta) + curr->size;
        if (next_ptr >= heap_end) {
            break;
        }
        curr = (BlockMeta *)next_ptr;
    }
    if (current_allocated > max_heap_usage) {
        max_heap_usage = current_allocated;
    }
}
#else
#define update_max_heap_usage() ((void)0)
#endif

static void coalesce_free_blocks(void)
{
    if (!initialized || heap_start == NULL) {
        return;
    }
    BlockMeta *current = heap_start;
    uint8_t *heap_end = (uint8_t *)heap + HEAP_SIZE;

    while ((uint8_t *)current < heap_end) {
        uint8_t *next_ptr = (uint8_t *)current + sizeof(BlockMeta) + current->size;
        if (next_ptr >= heap_end) {
            break;
        }
        BlockMeta *next = (BlockMeta *)next_ptr;
        if (current->is_free && next->is_free) {
            current->size += sizeof(BlockMeta) + next->size;
            continue;
        }
        current = next;
    }
}

void *my_malloc(size_t size)
{
    if (size == 0u) {
        return NULL;
    }
    size_t aligned_size = ALIGN_UP(size);
    if (!initialized) {
        init_heap();
    }
    uint8_t *heap_end = (uint8_t *)heap + HEAP_SIZE;
    BlockMeta *current = heap_start;

    while ((uint8_t *)current < heap_end) {
        if (current->is_free && current->size >= aligned_size) {
            if (current->size > aligned_size + sizeof(BlockMeta)) {
                BlockMeta *new_block = (BlockMeta *)((uint8_t *)current + sizeof(BlockMeta) + aligned_size);
                new_block->size = current->size - aligned_size - sizeof(BlockMeta);
                new_block->is_free = 1u;
                current->size = aligned_size;
            }
            current->is_free = 0u;
            update_max_heap_usage();
            return get_data_ptr(current);
        }
        uint8_t *next_ptr = (uint8_t *)current + sizeof(BlockMeta) + current->size;
        if (next_ptr >= heap_end) {
            break;
        }
        current = (BlockMeta *)next_ptr;
    }
    return NULL;
}

void *my_calloc(size_t nmemb, size_t size)
{
    size_t total_size = nmemb * size;
    void *ptr = my_malloc(total_size);
    if (ptr != NULL) {
        uint32_t *p = (uint32_t *)ptr;
        size_t count = ALIGN_UP(total_size) / sizeof(uint32_t);
        for (size_t i = 0; i < count; i++) {
            p[i] = 0u;
        }
    }
    return ptr;
}

void my_free(void *ptr)
{
    if (ptr == NULL || !initialized) {
        return;
    }
    BlockMeta *meta = get_meta_ptr(ptr);
    if ((uint8_t *)meta < (uint8_t *)heap || (uint8_t *)meta >= (uint8_t *)heap + HEAP_SIZE) {
        return;
    }
    if (meta->is_free) {
        return;
    }
    meta->is_free = 1u;
    coalesce_free_blocks();
}

#if ENABLE_HEAP_TEST
size_t get_total_free_memory(void)
{
    size_t total = 0;
    BlockMeta *curr = heap_start;
    uint8_t *heap_end = (uint8_t *)heap + HEAP_SIZE;
    if (!initialized || heap_start == NULL) return 0;
    while ((uint8_t *)curr < heap_end) {
        if (curr->is_free) total += curr->size;
        uint8_t *next_ptr = (uint8_t *)curr + sizeof(BlockMeta) + curr->size;
        if (next_ptr >= heap_end) break;
        curr = (BlockMeta *)next_ptr;
    }
    return total;
}

size_t get_total_allocated_memory(void)
{
    size_t total = 0;
    BlockMeta *curr = heap_start;
    uint8_t *heap_end = (uint8_t *)heap + HEAP_SIZE;
    if (!initialized || heap_start == NULL) return 0;
    while ((uint8_t *)curr < heap_end) {
        if (!curr->is_free) total += curr->size;
        uint8_t *next_ptr = (uint8_t *)curr + sizeof(BlockMeta) + curr->size;
        if (next_ptr >= heap_end) break;
        curr = (BlockMeta *)next_ptr;
    }
    return total;
}

uint32_t get_total_block_count(void)
{
    uint32_t count = 0;
    BlockMeta *curr = heap_start;
    uint8_t *heap_end = (uint8_t *)heap + HEAP_SIZE;
    if (!initialized || heap_start == NULL) return 0;
    while ((uint8_t *)curr < heap_end) {
        count++;
        uint8_t *next_ptr = (uint8_t *)curr + sizeof(BlockMeta) + curr->size;
        if (next_ptr >= heap_end) break;
        curr = (BlockMeta *)next_ptr;
    }
    return count;
}

void reset_max_heap_usage(void) { max_heap_usage = 0; }
size_t get_max_heap_usage(void) { return max_heap_usage; }
#endif

#else
typedef int scloudplus_malloc_iso_c_placeholder_t;
#endif

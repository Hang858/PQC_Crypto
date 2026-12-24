#include "malloc.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#if defined(USE_SYSTEM_STDLIB) && USE_SYSTEM_STDLIB && defined(__riscv)

#include <sys/reent.h>

#undef malloc
#undef calloc
#undef free
#undef realloc

/* Coalescing first-fit allocator over the linker heap [_end, _heap_end].
 * Replaces newlib-nano's non-extending top-chunk allocator so a large Sign
 * allocation reuses freed KeyGen/init memory right at _end instead of bumping
 * sbrk and wasting 3-12 KB of physical RAM. 8-byte aligned payload. */
#define HEAP_ALIGN_UP(x)   (((size_t)(x) + 7U) & ~(size_t)7U)
#define HEAP_ALIGN_DOWN(x) ((size_t)(x) & ~(size_t)7U)

typedef struct {
    uint32_t size;
    uint32_t is_free;
} HeapBlock;

volatile uint32_t ts300v_heap_cur = 0;
volatile uint32_t ts300v_heap_peak = 0;
volatile uint32_t ts300v_heap_high = 0;
volatile uint32_t ts300v_heap_calls = 0;
volatile uint32_t ts300v_heap_frees = 0;

static uintptr_t g_base = 0;
static uintptr_t g_limit = 0;
static uint8_t g_inited = 0;

static int heap_ensure_init(void) {
    extern char _end[];
    extern char _heap_end[];
    if (g_inited) {
        return g_limit > g_base;
    }
    uintptr_t b = HEAP_ALIGN_UP((uintptr_t)_end);
    uintptr_t e = HEAP_ALIGN_DOWN((uintptr_t)_heap_end);
    g_inited = 1U;
    if (e <= b + sizeof(HeapBlock)) {
        return 0;
    }
    g_base = b;
    g_limit = e;
    HeapBlock *first = (HeapBlock *)g_base;
    first->size = (uint32_t)(g_limit - g_base - sizeof(HeapBlock));
    first->is_free = 1U;
    return 1;
}

void *malloc(size_t size) {
    if (size == 0 || !heap_ensure_init()) {
        return NULL;
    }
    if (size > SIZE_MAX - 7U) {
        return NULL;
    }
    size_t need = HEAP_ALIGN_UP(size);
    uintptr_t p = g_base;
    while (p + sizeof(HeapBlock) <= g_limit) {
        HeapBlock *cur = (HeapBlock *)p;
        if (cur->is_free && cur->size >= need) {
            if (cur->size >= need + sizeof(HeapBlock) + 8U) {
                HeapBlock *nxt = (HeapBlock *)(p + sizeof(HeapBlock) + need);
                nxt->size = (uint32_t)(cur->size - need - sizeof(HeapBlock));
                nxt->is_free = 1U;
                cur->size = (uint32_t)need;
            }
            cur->is_free = 0U;
            uint32_t used = ts300v_heap_cur + cur->size;
            ts300v_heap_cur = used;
            if (used > ts300v_heap_peak) {
                ts300v_heap_peak = used;
            }
            uint32_t hi = (uint32_t)((p + sizeof(HeapBlock) + cur->size) - g_base);
            if (hi > ts300v_heap_high) {
                ts300v_heap_high = hi;
            }
            ts300v_heap_calls++;
            return (void *)(cur + 1);
        }
        p += sizeof(HeapBlock) + cur->size;
    }
    return NULL;
}

void free(void *ptr) {
    if (ptr == NULL || !g_inited) {
        return;
    }
    uintptr_t addr = (uintptr_t)ptr;
    if (addr < g_base + sizeof(HeapBlock) || addr >= g_limit) {
        return;
    }
    HeapBlock *blk = (HeapBlock *)(addr - sizeof(HeapBlock));
    if (blk->is_free) {
        return;
    }
    blk->is_free = 1U;
    if (blk->size <= ts300v_heap_cur) {
        ts300v_heap_cur -= blk->size;
    } else {
        ts300v_heap_cur = 0;
    }
    ts300v_heap_frees++;

    uintptr_t p = g_base;
    while (p + sizeof(HeapBlock) < g_limit) {
        HeapBlock *cur = (HeapBlock *)p;
        uintptr_t np = p + sizeof(HeapBlock) + cur->size;
        if (np + sizeof(HeapBlock) <= g_limit) {
            HeapBlock *nxt = (HeapBlock *)np;
            if (cur->is_free && nxt->is_free) {
                cur->size += (uint32_t)sizeof(HeapBlock) + nxt->size;
                continue;
            }
        }
        p = np;
    }
}

void *calloc(size_t nmemb, size_t size) {
    if (nmemb == 0 || size == 0 || nmemb > SIZE_MAX / size) {
        return NULL;
    }
    size_t total = nmemb * size;
    void *ptr = malloc(total);
    if (ptr != NULL) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void *realloc(void *ptr, size_t size) {
    if (ptr == NULL) {
        return malloc(size);
    }
    if (size == 0) {
        free(ptr);
        return NULL;
    }
    if (size > SIZE_MAX - 7U) {
        return NULL;
    }
    HeapBlock *blk = ((HeapBlock *)ptr) - 1;
    if (HEAP_ALIGN_UP(size) <= blk->size) {
        return ptr;
    }
    void *np = malloc(size);
    if (np != NULL) {
        memcpy(np, ptr, blk->size);
        free(ptr);
    }
    return np;
}

void *_malloc_r(struct _reent *r, size_t size) { (void)r; return malloc(size); }
void _free_r(struct _reent *r, void *ptr) { (void)r; free(ptr); }
void *_calloc_r(struct _reent *r, size_t n, size_t s) { (void)r; return calloc(n, s); }
void *_realloc_r(struct _reent *r, void *p, size_t s) { (void)r; return realloc(p, s); }

#if ENABLE_HEAP_TEST
void *my_malloc(size_t size) { return malloc(size); }
void *my_calloc(size_t nmemb, size_t size) { return calloc(nmemb, size); }
void my_free(void *ptr) { free(ptr); }
size_t get_total_allocated_memory(void) { return ts300v_heap_cur; }
void reset_max_heap_usage(void) { ts300v_heap_peak = ts300v_heap_cur; }
size_t get_max_heap_usage(void) { return ts300v_heap_peak; }
#endif

#elif defined(USE_SYSTEM_STDLIB) && USE_SYSTEM_STDLIB
/* Non-RISC-V host builds use the platform's own stdlib malloc/free. */
#else
#include <stdio.h>

#define ALIGN_UP_4(size) (((size) + 3) & ~3)

typedef struct {
    size_t size;
    uint32_t is_free;
} BlockMeta;

static uint32_t heap[HEAP_SIZE / 4];
static BlockMeta *heap_start = NULL;
static uint8_t initialized = 0;

static void init_heap(void) {
    if (initialized) return;
    heap_start = (BlockMeta *)heap;
    heap_start->size = HEAP_SIZE - sizeof(BlockMeta);
    heap_start->is_free = 1;
    initialized = 1;
}

void *my_malloc(size_t size) {
    if (size == 0) return NULL;
    size_t aligned_size = ALIGN_UP_4(size);
    init_heap();
    uint8_t *heap_end = (uint8_t *)heap + HEAP_SIZE;
    BlockMeta *cur = heap_start;
    while ((uint8_t *)cur < heap_end) {
        if (cur->is_free && cur->size >= aligned_size) {
            if (cur->size > aligned_size + sizeof(BlockMeta)) {
                BlockMeta *nb = (BlockMeta *)((uint8_t *)cur + sizeof(BlockMeta) + aligned_size);
                nb->size = cur->size - aligned_size - sizeof(BlockMeta);
                nb->is_free = 1;
                cur->size = aligned_size;
            }
            cur->is_free = 0;
            return (void *)(cur + 1);
        }
        uint8_t *np = (uint8_t *)cur + sizeof(BlockMeta) + cur->size;
        if (np >= heap_end) break;
        cur = (BlockMeta *)np;
    }
    return NULL;
}

void *my_calloc(size_t nmemb, size_t size) {
    size_t total = nmemb * size;
    void *p = my_malloc(total);
    if (p) memset(p, 0, total);
    return p;
}

void my_free(void *ptr) {
    if (!ptr || !initialized) return;
    BlockMeta *meta = ((BlockMeta *)ptr) - 1;
    uint8_t *heap_end = (uint8_t *)heap + HEAP_SIZE;
    if ((uint8_t *)meta < (uint8_t *)heap || (uint8_t *)meta >= heap_end || meta->is_free) return;
    meta->is_free = 1;
    BlockMeta *cur = heap_start;
    while ((uint8_t *)cur < heap_end) {
        uint8_t *np = (uint8_t *)cur + sizeof(BlockMeta) + cur->size;
        if (np >= heap_end) break;
        BlockMeta *nxt = (BlockMeta *)np;
        if (cur->is_free && nxt->is_free) {
            cur->size += sizeof(BlockMeta) + nxt->size;
            continue;
        }
        cur = nxt;
    }
}
#endif

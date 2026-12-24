#if defined(__riscv)

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/reent.h>

/* [核验说明] TS300V 合并式首次适配堆分配器（管理链接脚本的 [_end, _heap_end] 区间，8 字节对齐）：
 * newlib-nano 默认分配器释放顶部块后不会与后续 sbrk 合并，导致 init/KeyGen 释放后
 * Sign 再次申请 ~26 KB 时把堆顶多抬高约 11.6 KB；本实现每次 free 立即合并相邻空闲块，
 * 保证 Sign 复用 _end 处空间，整固件峰值 RAM（含 2 KB 栈）严格低于 40 KB，且不占静态 .bss。 */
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

static int heap_ensure_init(void)
{
    extern char _end[];
    extern char _heap_end[];
    if (g_inited)
        return g_limit > g_base;
    uintptr_t b = HEAP_ALIGN_UP((uintptr_t)_end);
    uintptr_t e = HEAP_ALIGN_DOWN((uintptr_t)_heap_end);
    g_inited = 1U;
    if (e <= b + sizeof(HeapBlock))
        return 0;
    g_base = b;
    g_limit = e;
    HeapBlock *first = (HeapBlock *)g_base;
    first->size = (uint32_t)(g_limit - g_base - sizeof(HeapBlock));
    first->is_free = 1U;
    return 1;
}

void *malloc(size_t size)
{
    if (size == 0 || !heap_ensure_init() || size > SIZE_MAX - 7U)
        return NULL;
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
            if (used > ts300v_heap_peak)
                ts300v_heap_peak = used;
            uint32_t hi = (uint32_t)((p + sizeof(HeapBlock) + cur->size) - g_base);
            if (hi > ts300v_heap_high)
                ts300v_heap_high = hi;
            ts300v_heap_calls++;
            return (void *)(cur + 1);
        }
        p += sizeof(HeapBlock) + cur->size;
    }
    return NULL;
}

void free(void *ptr)
{
    if (ptr == NULL || !g_inited)
        return;
    uintptr_t addr = (uintptr_t)ptr;
    if (addr < g_base + sizeof(HeapBlock) || addr >= g_limit)
        return;
    HeapBlock *blk = (HeapBlock *)(addr - sizeof(HeapBlock));
    if (blk->is_free)
        return;
    blk->is_free = 1U;
    ts300v_heap_cur = (blk->size <= ts300v_heap_cur) ? (ts300v_heap_cur - blk->size) : 0U;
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

void *calloc(size_t nmemb, size_t size)
{
    if (nmemb == 0 || size == 0 || nmemb > SIZE_MAX / size)
        return NULL;
    size_t total = nmemb * size;
    void *ptr = malloc(total);
    if (ptr != NULL)
        memset(ptr, 0, total);
    return ptr;
}

void *realloc(void *ptr, size_t size)
{
    if (ptr == NULL)
        return malloc(size);
    if (size == 0) {
        free(ptr);
        return NULL;
    }
    if (size > SIZE_MAX - 7U)
        return NULL;
    HeapBlock *blk = ((HeapBlock *)ptr) - 1;
    if (HEAP_ALIGN_UP(size) <= blk->size)
        return ptr;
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

#endif

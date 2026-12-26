#include "heap.h"
#include "string.h"
#include <stddef.h>
#include <stdint.h>

#define HEAP_MAGIC_USED 0x4B484541u /* "KHEA" */
#define HEAP_MAGIC_FREE 0x4B465245u /* "KFRE" */

struct heap_block {
    uint32_t magic;
    uint32_t is_free;
    size_t size;
    struct heap_block *next;
    struct heap_block *prev;
};

#define HEAP_HEADER_SIZE \
    ((sizeof(struct heap_block) + (HEAP_ALIGN - 1u)) & ~(size_t)(HEAP_ALIGN - 1u))

static uintptr_t heap_start;
static uintptr_t heap_end;
static struct heap_block *heap_head;
static uint32_t heap_allocs;
static uint32_t heap_frees;

static size_t align_up(size_t value, size_t align)
{
    return (value + (align - 1u)) & ~(align - 1u);
}

int heap_init_region(void *base, size_t size)
{
    uintptr_t raw = (uintptr_t)base;
    uintptr_t aligned = (raw + (HEAP_ALIGN - 1u)) & ~(uintptr_t)(HEAP_ALIGN - 1u);
    size_t lost;
    size_t usable;

    if (base == NULL || aligned < raw)
        return -1;

    lost = (size_t)(aligned - raw);
    if (size <= lost + HEAP_HEADER_SIZE + HEAP_ALIGN)
        return -1;

    usable = (size - lost) & ~(size_t)(HEAP_ALIGN - 1u);
    if (usable <= HEAP_HEADER_SIZE + HEAP_ALIGN)
        return -1;

    heap_start = aligned;
    heap_end = aligned + usable;
    heap_head = (struct heap_block *)aligned;
    heap_head->magic = HEAP_MAGIC_FREE;
    heap_head->is_free = 1u;
    heap_head->size = usable - HEAP_HEADER_SIZE;
    heap_head->next = NULL;
    heap_head->prev = NULL;
    heap_allocs = 0u;
    heap_frees = 0u;
    return 0;
}

void *kmalloc(size_t size)
{
    size_t req;
    struct heap_block *cur;

    if (heap_head == NULL || size == 0u)
        return NULL;

    req = align_up(size, HEAP_ALIGN);
    if (req < size)
        return NULL;

    for (cur = heap_head; cur != NULL; cur = cur->next) {
        if (!cur->is_free || cur->magic != HEAP_MAGIC_FREE)
            continue;
        if (cur->size < req)
            continue;

        if (cur->size >= req + HEAP_HEADER_SIZE + HEAP_ALIGN) {
            uintptr_t split_addr = (uintptr_t)cur + HEAP_HEADER_SIZE + req;
            struct heap_block *split = (struct heap_block *)split_addr;

            split->magic = HEAP_MAGIC_FREE;
            split->is_free = 1u;
            split->size = cur->size - req - HEAP_HEADER_SIZE;
            split->next = cur->next;
            split->prev = cur;

            if (cur->next != NULL)
                cur->next->prev = split;

            cur->next = split;
            cur->size = req;
        }

        cur->magic = HEAP_MAGIC_USED;
        cur->is_free = 0u;
        ++heap_allocs;
        return (void *)((uintptr_t)cur + HEAP_HEADER_SIZE);
    }

    return NULL;
}

static struct heap_block *coalesce_forward(struct heap_block *blk)
{
    while (blk->next != NULL &&
           blk->next->is_free &&
           blk->next->magic == HEAP_MAGIC_FREE) {
        struct heap_block *nxt = blk->next;

        blk->size += HEAP_HEADER_SIZE + nxt->size;
        blk->next = nxt->next;
        if (nxt->next != NULL)
            nxt->next->prev = blk;
    }
    return blk;
}

int kfree_checked(void *ptr)
{
    uintptr_t addr;
    uintptr_t blk_addr;
    struct heap_block *blk;

    if (ptr == NULL || heap_head == NULL)
        return -1;

    addr = (uintptr_t)ptr;
    if (addr < heap_start + HEAP_HEADER_SIZE || addr >= heap_end)
        return -1;

    if ((addr & (HEAP_ALIGN - 1u)) != 0u)
        return -1;

    blk_addr = addr - HEAP_HEADER_SIZE;
    blk = (struct heap_block *)blk_addr;

    if (blk->magic != HEAP_MAGIC_USED || blk->is_free != 0u)
        return -1;

    blk->magic = HEAP_MAGIC_FREE;
    blk->is_free = 1u;
    ++heap_frees;

    blk = coalesce_forward(blk);
    if (blk->prev != NULL &&
        blk->prev->is_free &&
        blk->prev->magic == HEAP_MAGIC_FREE) {
        (void)coalesce_forward(blk->prev);
    }

    return 0;
}

void kfree(void *ptr)
{
    (void)kfree_checked(ptr);
}

void heap_get_stats(struct heap_stats *out)
{
    struct heap_block *cur;
    size_t used = 0u;
    size_t free_b = 0u;
    uint32_t blocks = 0u;
    uint32_t free_blks = 0u;

    if (out == NULL)
        return;

    for (cur = heap_head; cur != NULL; cur = cur->next) {
        ++blocks;
        if (cur->is_free) {
            ++free_blks;
            free_b += cur->size;
        } else {
            used += cur->size;
        }
    }

    out->total_bytes = (heap_end >= heap_start) ? (size_t)(heap_end - heap_start) : 0u;
    out->used_bytes = used;
    out->free_bytes = free_b;
    out->block_count = blocks;
    out->free_blocks = free_blks;
    out->alloc_count = heap_allocs;
    out->free_count = heap_frees;
}

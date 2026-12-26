#ifndef BAREMETAL32_HEAP_H
#define BAREMETAL32_HEAP_H

#include <stddef.h>
#include <stdint.h>

#define HEAP_ALIGN 16u

struct heap_stats {
    size_t total_bytes;
    size_t used_bytes;
    size_t free_bytes;
    uint32_t block_count;
    uint32_t free_blocks;
    uint32_t alloc_count;
    uint32_t free_count;
};

int heap_init_region(void *base, size_t size);
void *kmalloc(size_t size);
void kfree(void *ptr);
int kfree_checked(void *ptr);
void heap_get_stats(struct heap_stats *out);

#endif

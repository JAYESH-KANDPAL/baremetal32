#include "heap.h"
#include "string.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static uint8_t arena[64 * 1024] __attribute__((aligned(16)));

int main(void)
{
    struct heap_stats stats;
    void *a;
    void *b;
    void *c;
    void *big;
    uint8_t *p;
    size_t i;

    assert(heap_init_region(NULL, sizeof(arena)) != 0);
    assert(heap_init_region(arena, 8u) != 0);
    assert(heap_init_region(arena, sizeof(arena)) == 0);

    assert(kmalloc(0u) == NULL);

    a = kmalloc(100u);
    b = kmalloc(200u);
    c = kmalloc(50u);
    assert(a != NULL && b != NULL && c != NULL);
    assert(((uintptr_t)a & (HEAP_ALIGN - 1u)) == 0u);
    assert(((uintptr_t)b & (HEAP_ALIGN - 1u)) == 0u);
    assert(((uintptr_t)c & (HEAP_ALIGN - 1u)) == 0u);
    assert(a != b && b != c && a != c);

    p = (uint8_t *)a;
    for (i = 0u; i < 100u; ++i)
        p[i] = (uint8_t)(i & 0xFFu);
    for (i = 0u; i < 100u; ++i)
        assert(p[i] == (uint8_t)(i & 0xFFu));

    /* Double-free and invalid pointers must be rejected. */
    assert(kfree_checked(NULL) != 0);
    assert(kfree_checked((void *)((uintptr_t)a + 4u)) != 0);
    assert(kfree_checked((void *)arena) != 0);

    /* Free middle, left, then right to verify forward & backward coalescing. */
    assert(kfree_checked(b) == 0);
    assert(kfree_checked(b) != 0);
    assert(kfree_checked(a) == 0);
    assert(kfree_checked(c) == 0);

    heap_get_stats(&stats);
    assert(stats.block_count == 1u);
    assert(stats.free_blocks == 1u);
    assert(stats.used_bytes == 0u);
    assert(stats.alloc_count == 3u);
    assert(stats.free_count == 3u);

    /* Full region minus one header should now fit again. */
    big = kmalloc(stats.free_bytes);
    assert(big != NULL);
    assert(kmalloc(16u) == NULL);
    assert(kfree_checked(big) == 0);

    heap_get_stats(&stats);
    assert(stats.block_count == 1u);
    assert(stats.used_bytes == 0u);

    printf("test_heap: all assertions passed\n");
    return 0;
}

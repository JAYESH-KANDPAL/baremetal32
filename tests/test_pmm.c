#include "pmm.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    struct multiboot_mmap_entry mmap[2];
    struct multiboot_info mbi;
    struct pmm_stats stats;
    uint32_t kernel_start = 0x00100000u;
    uint32_t kernel_end   = 0x00110000u; /* 16 frames (64 KiB) */
    uint32_t f1;
    uint32_t f2;

    /* Region 0: low memory 0..640 KiB */
    mmap[0].size = sizeof(struct multiboot_mmap_entry) - sizeof(uint32_t);
    mmap[0].addr = 0x00000000u;
    mmap[0].len  = 0x000A0000u;
    mmap[0].type = MULTIBOOT_MEMORY_AVAILABLE;

    /* Region 1: 1 MiB..16 MiB (15 MiB available) */
    mmap[1].size = sizeof(struct multiboot_mmap_entry) - sizeof(uint32_t);
    mmap[1].addr = 0x00100000u;
    mmap[1].len  = 0x00F00000u;
    mmap[1].type = MULTIBOOT_MEMORY_AVAILABLE;

    mbi = (struct multiboot_info){0};
    mbi.flags = MULTIBOOT_INFO_MEM_MAP;
    mbi.mmap_addr = (uint32_t)(uintptr_t)mmap;
    mbi.mmap_length = (uint32_t)sizeof(mmap);

    pmm_init(&mbi, kernel_start, kernel_end);
    pmm_get_stats(&stats);

    assert(stats.total_frames == 4096u);
    assert(stats.free_frames > 0u);

    /* Allocate two distinct 4 KiB-aligned frames above kernel_end. */
    f1 = pmm_alloc_frame();
    f2 = pmm_alloc_frame();
    assert(f1 >= kernel_end);
    assert(f2 >= kernel_end);
    assert(f1 != f2);
    assert((f1 & (PMM_FRAME_SIZE - 1u)) == 0u);
    assert((f2 & (PMM_FRAME_SIZE - 1u)) == 0u);

    /* Reject invalid frees: unaligned, low memory, kernel image. */
    assert(pmm_free_frame(f1 + 1u) == -1);
    assert(pmm_free_frame(0x00001000u) == -1);
    assert(pmm_free_frame(kernel_start) == -1);

    /* Free and reject double-free. */
    assert(pmm_free_frame(f1) == 0);
    assert(pmm_free_frame(f1) == -1);
    assert(pmm_free_frame(f2) == 0);

    pmm_get_stats(&stats);
    assert(stats.used_frames + stats.free_frames == stats.total_frames);

    puts("test_pmm: all assertions passed");
    return 0;
}

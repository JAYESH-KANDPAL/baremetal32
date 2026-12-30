#include "pmm.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#if defined(__linux__) && defined(__x86_64__)
#include <sys/mman.h>
#endif

int main(void)
{
    struct multiboot_mmap_entry *mmap_entries;
#if defined(__linux__) && defined(__x86_64__)
    /* Multiboot v1 stores mmap_addr as uint32_t; map below 4 GiB on 64-bit hosts. */
    mmap_entries = (struct multiboot_mmap_entry *)mmap(
        NULL,
        sizeof(struct multiboot_mmap_entry) * 2u,
        PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT,
        -1,
        0);
    assert(mmap_entries != MAP_FAILED);
#else
    struct multiboot_mmap_entry mmap_stack[2];
    mmap_entries = mmap_stack;
#endif
    struct multiboot_info mbi;
    struct pmm_stats stats;
    uint32_t kernel_start = 0x00100000u;
    uint32_t kernel_end   = 0x00110000u; /* 16 frames (64 KiB) */
    uint32_t f1;
    uint32_t f2;

    /* Region 0: low memory 0..640 KiB */
    mmap_entries[0].size = sizeof(struct multiboot_mmap_entry) - sizeof(uint32_t);
    mmap_entries[0].addr = 0x00000000u;
    mmap_entries[0].len  = 0x000A0000u;
    mmap_entries[0].type = MULTIBOOT_MEMORY_AVAILABLE;

    /* Region 1: 1 MiB..16 MiB (15 MiB available) */
    mmap_entries[1].size = sizeof(struct multiboot_mmap_entry) - sizeof(uint32_t);
    mmap_entries[1].addr = 0x00100000u;
    mmap_entries[1].len  = 0x00F00000u;
    mmap_entries[1].type = MULTIBOOT_MEMORY_AVAILABLE;

    mbi = (struct multiboot_info){0};
    mbi.flags = MULTIBOOT_INFO_MEM_MAP;
    mbi.mmap_addr = (uint32_t)(uintptr_t)mmap_entries;
    mbi.mmap_length = (uint32_t)(sizeof(struct multiboot_mmap_entry) * 2u);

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

#if defined(__linux__) && defined(__x86_64__)
    munmap(mmap_entries, sizeof(struct multiboot_mmap_entry) * 2u);
#endif

    puts("test_pmm: all assertions passed");
    return 0;
}
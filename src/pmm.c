#include "pmm.h"
#include "string.h"
#include <stddef.h>
#include <stdint.h>

#define LOW_MEM_END 0x00100000u

static uint32_t bitmap[PMM_MAX_FRAMES / 32u];
static uint32_t managed_frames;
static uint32_t protected_start_frame;
static uint32_t protected_end_frame;

static void bitmap_set(uint32_t frame)
{
    bitmap[frame / 32u] |= (1u << (frame % 32u));
}

static void bitmap_clear(uint32_t frame)
{
    bitmap[frame / 32u] &= ~(1u << (frame % 32u));
}

static int bitmap_test(uint32_t frame)
{
    return (bitmap[frame / 32u] & (1u << (frame % 32u))) != 0u;
}

static uint32_t align_up_frame(uint32_t addr)
{
    return (addr + PMM_FRAME_SIZE - 1u) / PMM_FRAME_SIZE;
}

static void mark_region_free(uint32_t base, uint32_t end)
{
    uint32_t start_frame;
    uint32_t stop_frame;
    uint32_t f;

    if (end <= base)
        return;

    start_frame = align_up_frame(base);
    stop_frame = end / PMM_FRAME_SIZE;
    if (stop_frame > managed_frames)
        stop_frame = managed_frames;

    for (f = start_frame; f < stop_frame; ++f)
        bitmap_clear(f);
}

static void mark_region_used(uint32_t base, uint32_t end)
{
    uint32_t start_frame;
    uint32_t stop_frame;
    uint32_t f;

    if (end <= base)
        return;

    start_frame = base / PMM_FRAME_SIZE;
    stop_frame = align_up_frame(end);
    if (stop_frame > managed_frames)
        stop_frame = managed_frames;

    for (f = start_frame; f < stop_frame; ++f)
        bitmap_set(f);
}

void pmm_init(const struct multiboot_info *mbi,
              uint32_t kernel_start,
              uint32_t kernel_end)
{
    uint64_t max_bytes = (uint64_t)PMM_MAX_FRAMES * (uint64_t)PMM_FRAME_SIZE;
    uint32_t highest_addr = 0u;

    memset(bitmap, 0xFF, sizeof(bitmap));
    managed_frames = 0u;

    if (mbi != NULL && (mbi->flags & MULTIBOOT_INFO_MEM_MAP) != 0u) {
        uintptr_t cur = (uintptr_t)mbi->mmap_addr;
        uintptr_t end = cur + (uintptr_t)mbi->mmap_length;

        while (cur + sizeof(uint32_t) <= end) {
            const struct multiboot_mmap_entry *e =
                (const struct multiboot_mmap_entry *)cur;
            uint64_t reg_end;

            if (e->size < 20u)
                break;

            if (e->type == MULTIBOOT_MEMORY_AVAILABLE && e->addr < max_bytes) {
                reg_end = e->addr + e->len;
                if (reg_end > max_bytes || reg_end < e->addr)
                    reg_end = max_bytes;
                if ((uint32_t)reg_end > highest_addr)
                    highest_addr = (uint32_t)reg_end;
            }
            cur += (uintptr_t)e->size + sizeof(e->size);
        }

        managed_frames = highest_addr / PMM_FRAME_SIZE;
        if (managed_frames > PMM_MAX_FRAMES)
            managed_frames = PMM_MAX_FRAMES;

        cur = (uintptr_t)mbi->mmap_addr;
        while (cur + sizeof(uint32_t) <= end) {
            const struct multiboot_mmap_entry *e =
                (const struct multiboot_mmap_entry *)cur;
            uint64_t reg_end;

            if (e->size < 20u)
                break;

            if (e->type == MULTIBOOT_MEMORY_AVAILABLE && e->addr < max_bytes) {
                reg_end = e->addr + e->len;
                if (reg_end > max_bytes || reg_end < e->addr)
                    reg_end = max_bytes;
                mark_region_free((uint32_t)e->addr, (uint32_t)reg_end);
            }
            cur += (uintptr_t)e->size + sizeof(e->size);
        }
    } else if (mbi != NULL && (mbi->flags & MULTIBOOT_INFO_MEMORY) != 0u) {
        uint64_t upper_end = (uint64_t)LOW_MEM_END + (uint64_t)mbi->mem_upper * 1024u;
        if (upper_end > max_bytes)
            upper_end = max_bytes;
        highest_addr = (uint32_t)upper_end;
        managed_frames = highest_addr / PMM_FRAME_SIZE;
        mark_region_free(LOW_MEM_END, highest_addr);
    }

    /* Protect low memory (<1 MiB) and the loaded kernel image. */
    mark_region_used(0u, LOW_MEM_END);
    mark_region_used(kernel_start, kernel_end);

    protected_start_frame = kernel_start / PMM_FRAME_SIZE;
    protected_end_frame = align_up_frame(kernel_end);
}

uint32_t pmm_alloc_frame(void)
{
    uint32_t word_count = (managed_frames + 31u) / 32u;
    uint32_t i;

    for (i = 0u; i < word_count; ++i) {
        if (bitmap[i] != 0xFFFFFFFFu) {
            uint32_t bit;
            for (bit = 0u; bit < 32u; ++bit) {
                uint32_t frame = i * 32u + bit;
                if (frame >= managed_frames)
                    return 0u;
                if (!bitmap_test(frame)) {
                    bitmap_set(frame);
                    return frame * PMM_FRAME_SIZE;
                }
            }
        }
    }
    return 0u;
}

int pmm_free_frame(uint32_t phys_addr)
{
    uint32_t frame;
    uint32_t low_frames = LOW_MEM_END / PMM_FRAME_SIZE;

    if ((phys_addr & (PMM_FRAME_SIZE - 1u)) != 0u)
        return -1;

    frame = phys_addr / PMM_FRAME_SIZE;
    if (frame >= managed_frames || frame < low_frames)
        return -1;

    if (frame >= protected_start_frame && frame < protected_end_frame)
        return -1;

    if (!bitmap_test(frame))
        return -1;

    bitmap_clear(frame);
    return 0;
}

void pmm_get_stats(struct pmm_stats *out)
{
    uint32_t used = 0u;
    uint32_t f;

    if (out == NULL)
        return;

    for (f = 0u; f < managed_frames; ++f) {
        if (bitmap_test(f))
            ++used;
    }

    out->total_frames = managed_frames;
    out->used_frames = used;
    out->free_frames = managed_frames - used;
    out->total_kib = managed_frames * (PMM_FRAME_SIZE / 1024u);
}

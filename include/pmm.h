#ifndef BAREMETAL32_PMM_H
#define BAREMETAL32_PMM_H

#include <stdint.h>
#include "multiboot.h"

#define PMM_FRAME_SIZE 4096u
/* Bitmap tracks up to 512 MiB of physical address space (131,072 frames). */
#define PMM_MAX_FRAMES (128u * 1024u)

struct pmm_stats {
    uint32_t total_frames;
    uint32_t used_frames;
    uint32_t free_frames;
    uint32_t total_kib;
};

void pmm_init(const struct multiboot_info *mbi,
              uint32_t kernel_start,
              uint32_t kernel_end);
uint32_t pmm_alloc_frame(void);
int pmm_free_frame(uint32_t phys_addr);
void pmm_get_stats(struct pmm_stats *out);

#endif

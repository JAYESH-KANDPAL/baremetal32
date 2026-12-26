#ifndef BAREMETAL32_PAGING_H
#define BAREMETAL32_PAGING_H

#include <stdint.h>

#define PAGING_IDENTITY_TABLES 4u
#define PAGING_PAGE_SIZE       4096u
#define PAGING_ENTRIES         1024u
#define PAGING_IDENTITY_BYTES  (PAGING_IDENTITY_TABLES * PAGING_ENTRIES * PAGING_PAGE_SIZE)

void paging_init(void);
int paging_is_enabled(void);
uint32_t paging_cr3(void);
uint32_t paging_mapped_bytes(void);
int paging_virt_to_phys(uint32_t virt, uint32_t *phys_out);

#endif

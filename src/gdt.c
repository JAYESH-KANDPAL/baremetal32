#include "gdt.h"
#include <stdint.h>

struct gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_middle;
    uint8_t access;
    uint8_t granularity;
    uint8_t base_high;
} __attribute__((packed));

struct gdt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

extern void gdt_flush(uint32_t gdt_ptr_addr);

static struct gdt_entry gdt_entries[5];
static struct gdt_ptr gdt_descriptor;

static void gdt_set_gate(uint32_t index,
                         uint32_t base,
                         uint32_t limit,
                         uint8_t access,
                         uint8_t gran)
{
    gdt_entries[index].base_low = (uint16_t)(base & 0xFFFFu);
    gdt_entries[index].base_middle = (uint8_t)((base >> 16) & 0xFFu);
    gdt_entries[index].base_high = (uint8_t)((base >> 24) & 0xFFu);

    gdt_entries[index].limit_low = (uint16_t)(limit & 0xFFFFu);
    gdt_entries[index].granularity = (uint8_t)((limit >> 16) & 0x0Fu);
    gdt_entries[index].granularity |= (uint8_t)(gran & 0xF0u);
    gdt_entries[index].access = access;
}

void gdt_init(void)
{
    gdt_descriptor.limit = (uint16_t)(sizeof(gdt_entries) - 1u);
    gdt_descriptor.base = (uint32_t)&gdt_entries;

    gdt_set_gate(0u, 0u, 0u, 0x00u, 0x00u);                /* Null descriptor */
    gdt_set_gate(1u, 0u, 0xFFFFFFFFu, 0x9Au, 0xCFu);       /* Kernel code */
    gdt_set_gate(2u, 0u, 0xFFFFFFFFu, 0x92u, 0xCFu);       /* Kernel data */
    gdt_set_gate(3u, 0u, 0xFFFFFFFFu, 0xFAu, 0xCFu);       /* User code */
    gdt_set_gate(4u, 0u, 0xFFFFFFFFu, 0xF2u, 0xCFu);       /* User data */

    gdt_flush((uint32_t)&gdt_descriptor);
}

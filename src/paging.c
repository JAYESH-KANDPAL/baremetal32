#include "paging.h"
#include "console.h"
#include "idt.h"
#include "io.h"
#include "string.h"
#include <stddef.h>
#include <stdint.h>

#define PTE_PRESENT 0x001u
#define PTE_RW      0x002u
#define CR0_PG      0x80000000u

static uint32_t page_directory[PAGING_ENTRIES] __attribute__((aligned(4096)));
static uint32_t page_tables[PAGING_IDENTITY_TABLES][PAGING_ENTRIES] __attribute__((aligned(4096)));

static void page_fault_handler(const struct registers *regs)
{
    uint32_t fault_addr = read_cr2();
    uint32_t err = regs->err_code;

    console_set_color(12u, 0u);
    kprintf("\n[KERNEL PANIC] Page Fault (#PF) at CR2=0x%08x\n", fault_addr);
    console_set_color(7u, 0u);
    kprintf("  reason : %s, %s, %s%s%s\n",
            (err & 0x01u) ? "protection-violation" : "non-present-page",
            (err & 0x02u) ? "write" : "read",
            (err & 0x04u) ? "user-mode" : "supervisor",
            (err & 0x08u) ? ", reserved-bit" : "",
            (err & 0x10u) ? ", instr-fetch" : "");
    kprintf("  eip=0x%08x  cs=0x%04x  eflags=0x%08x  err=0x%08x\n",
            regs->eip, regs->cs, regs->eflags, err);

    for (;;) {
        cpu_cli();
        cpu_hlt();
    }
}

void paging_init(void)
{
    uint32_t t;
    uint32_t i;
    uint32_t cr0;

    memset(page_directory, 0, sizeof(page_directory));

    for (t = 0u; t < PAGING_IDENTITY_TABLES; ++t) {
        uint32_t base = t * PAGING_ENTRIES * PAGING_PAGE_SIZE;
        for (i = 0u; i < PAGING_ENTRIES; ++i) {
            uint32_t phys = base + i * PAGING_PAGE_SIZE;
            page_tables[t][i] = phys | PTE_PRESENT | PTE_RW;
        }
        page_directory[t] = ((uint32_t)(uintptr_t)&page_tables[t][0]) | PTE_PRESENT | PTE_RW;
    }

    isr_register_handler(14u, page_fault_handler);

    write_cr3((uint32_t)(uintptr_t)page_directory);
    cr0 = read_cr0();
    write_cr0(cr0 | CR0_PG);
}

int paging_is_enabled(void)
{
    return (read_cr0() & CR0_PG) != 0u;
}

uint32_t paging_cr3(void)
{
    return read_cr3();
}

uint32_t paging_mapped_bytes(void)
{
    return PAGING_IDENTITY_BYTES;
}

int paging_virt_to_phys(uint32_t virt, uint32_t *phys_out)
{
    uint32_t pde_idx = virt >> 22;
    uint32_t pte_idx = (virt >> 12) & 0x3FFu;
    uint32_t offset = virt & 0xFFFu;
    uint32_t pde;
    uint32_t pte;

    if (phys_out == NULL || pde_idx >= PAGING_IDENTITY_TABLES)
        return -1;

    pde = page_directory[pde_idx];
    if ((pde & PTE_PRESENT) == 0u)
        return -1;

    pte = page_tables[pde_idx][pte_idx];
    if ((pte & PTE_PRESENT) == 0u)
        return -1;

    *phys_out = (pte & 0xFFFFF000u) | offset;
    return 0;
}

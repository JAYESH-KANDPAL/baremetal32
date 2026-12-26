#include "console.h"
#include "cpu.h"
#include "fmt.h"
#include "gdt.h"
#include "heap.h"
#include "idt.h"
#include "io.h"
#include "keyboard.h"
#include "multiboot.h"
#include "paging.h"
#include "pmm.h"
#include "serial.h"
#include "shell.h"
#include "string.h"
#include "timer.h"
#include <stdint.h>

#define KERNEL_HEAP_FRAMES 64u /* 256 KiB initial kernel heap */

extern char __kernel_start;
extern char __kernel_end;

static int init_kernel_heap(uint32_t *base_out, uint32_t *size_out)
{
    uint32_t first = pmm_alloc_frame();
    uint32_t prev = first;
    uint32_t i;

    if (first == 0u)
        return -1;

    for (i = 1u; i < KERNEL_HEAP_FRAMES; ++i) {
        uint32_t next = pmm_alloc_frame();
        if (next != prev + PMM_FRAME_SIZE) {
            if (next != 0u)
                (void)pmm_free_frame(next);
            break;
        }
        prev = next;
    }

    if (first + (i * PMM_FRAME_SIZE) > paging_mapped_bytes())
        return -1;

    if (heap_init_region((void *)(uintptr_t)first, (size_t)i * PMM_FRAME_SIZE) != 0)
        return -1;

    if (base_out != NULL)
        *base_out = first;
    if (size_out != NULL)
        *size_out = i * PMM_FRAME_SIZE;
    return 0;
}

static int run_kernel_self_tests(void)
{
    struct pmm_stats before;
    struct pmm_stats after;
    struct heap_stats hb;
    struct heap_stats ha;
    uint32_t f1;
    uint32_t f2;
    uint32_t phys = 0u;
    char fmt_buf[32];
    void *p1;
    void *p2;

    if (fmt_snprintf(fmt_buf, sizeof(fmt_buf), "0x%04x:%d", 0x2Au, -7) <= 0 ||
        strcmp(fmt_buf, "0x002a:-7") != 0) {
        kprintf("[FAIL] fmt_snprintf self-test failed: '%s'\n", fmt_buf);
        return -1;
    }

    pmm_get_stats(&before);
    f1 = pmm_alloc_frame();
    f2 = pmm_alloc_frame();
    if (f1 == 0u || f2 == 0u || f1 == f2) {
        kprintf("[FAIL] pmm_alloc_frame returned invalid frames (0x%08x, 0x%08x)\n",
                f1, f2);
        return -1;
    }
    if (pmm_free_frame(f1) != 0 || pmm_free_frame(f2) != 0) {
        kprintf("[FAIL] pmm_free_frame failed\n");
        return -1;
    }
    if (pmm_free_frame(f1) == 0) {
        kprintf("[FAIL] pmm_free_frame accepted double-free\n");
        return -1;
    }
    pmm_get_stats(&after);
    if (before.free_frames != after.free_frames) {
        kprintf("[FAIL] PMM leak detected (%u != %u)\n",
                before.free_frames, after.free_frames);
        return -1;
    }

    if (!paging_is_enabled() ||
        paging_virt_to_phys(0x000B8000u, &phys) != 0 ||
        phys != 0x000B8000u) {
        kprintf("[FAIL] Paging identity map verification failed\n");
        return -1;
    }

    heap_get_stats(&hb);
    p1 = kmalloc(64u);
    p2 = kmalloc(128u);
    if (p1 == NULL || p2 == NULL ||
        ((uintptr_t)p1 & (HEAP_ALIGN - 1u)) != 0u ||
        ((uintptr_t)p2 & (HEAP_ALIGN - 1u)) != 0u) {
        kprintf("[FAIL] kmalloc self-test failed\n");
        return -1;
    }
    memset(p1, 0xA5, 64u);
    memset(p2, 0x5A, 128u);
    if (kfree_checked(p1) != 0 || kfree_checked(p1) == 0 || kfree_checked(p2) != 0) {
        kprintf("[FAIL] kfree_checked double-free guard failed\n");
        return -1;
    }
    heap_get_stats(&ha);
    if (hb.free_bytes != ha.free_bytes || ha.free_blocks != 1u) {
        kprintf("[FAIL] heap coalescing check failed (free_blocks=%u)\n",
                ha.free_blocks);
        return -1;
    }

    return 0;
}

void kmain(uint32_t multiboot_magic, const struct multiboot_info *mbi)
{
    struct cpu_info cpu;
    struct pmm_stats stats;
    uint32_t kstart = (uint32_t)(uintptr_t)&__kernel_start;
    uint32_t kend = (uint32_t)(uintptr_t)&__kernel_end;
    uint32_t heap_base = 0u;
    uint32_t heap_bytes = 0u;
    int heap_ok;

    serial_init();
    console_init();

    console_set_color(11u, 0u);
    kprintf("BareMetal32");
    console_set_color(7u, 0u);
    kprintf(" - 32-bit x86 Freestanding Kernel\n");
    kprintf("--------------------------------------------------\n");

    gdt_init();
    kprintf("[OK] GDT loaded (flat 4 GiB ring 0/3 segments)\n");

    idt_init();
    kprintf("[OK] IDT & 8259 PIC initialized (vectors 0..47)\n");

    timer_init(100u);
    keyboard_init();
    kprintf("[OK] PIT (100 Hz) & PS/2 keyboard initialized\n");

    cpu_detect(&cpu);
    kprintf("[OK] CPU vendor   : %s (fam=%u mod=%u step=%u)\n",
            cpu.vendor, cpu.family, cpu.model, cpu.stepping);

    if (multiboot_magic != MULTIBOOT_BOOTLOADER_MAGIC) {
        kprintf("[WARN] Unexpected Multiboot magic: 0x%08x\n", multiboot_magic);
    }

    pmm_init(mbi, kstart, kend);
    pmm_get_stats(&stats);
    kprintf("[OK] Kernel image : 0x%08x - 0x%08x (%u KiB)\n",
            kstart, kend, (kend - kstart + 1023u) / 1024u);
    kprintf("[OK] PMM bitmap   : %u MiB (%u free / %u total 4 KiB frames)\n",
            stats.total_kib / 1024u, stats.free_frames, stats.total_frames);

    paging_init();
    kprintf("[OK] Paging ON    : CR3=0x%08x (0..%u MiB identity-mapped)\n",
            paging_cr3(), paging_mapped_bytes() / (1024u * 1024u));

    heap_ok = init_kernel_heap(&heap_base, &heap_bytes);
    if (heap_ok == 0) {
        kprintf("[OK] Kernel heap  : 0x%08x (%u KiB coalescing allocator)\n",
                heap_base, heap_bytes / 1024u);
    } else {
        kprintf("[FAIL] Kernel heap initialization failed\n");
    }

    if (heap_ok == 0 && run_kernel_self_tests() == 0) {
        console_set_color(10u, 0u);
        kprintf("[BOOT_OK] BareMetal32 self-tests passed\n");
        console_set_color(7u, 0u);
    }

    cpu_sti();
    shell_run();
}

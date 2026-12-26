#include "shell.h"
#include "console.h"
#include "cpu.h"
#include "heap.h"
#include "io.h"
#include "keyboard.h"
#include "paging.h"
#include "pmm.h"
#include "serial.h"
#include "string.h"
#include "timer.h"
#include <stdint.h>

#define SHELL_LINE_MAX 128u

static int read_input_char(char *out)
{
    if (keyboard_try_getc(out))
        return 1;
    if (serial_try_getc(out)) {
        if (*out == '\r')
            *out = '\n';
        else if (*out == 0x7F)
            *out = '\b';
        return 1;
    }
    return 0;
}

static const char *skip_spaces(const char *s)
{
    while (*s == ' ')
        ++s;
    return s;
}

static int parse_hex_u32(const char *s, uint32_t *out, const char **end_out)
{
    uint32_t val = 0u;
    int digits = 0;

    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        s += 2;

    while (*s != '\0' && *s != ' ') {
        uint32_t d;
        if (*s >= '0' && *s <= '9')
            d = (uint32_t)(*s - '0');
        else if (*s >= 'a' && *s <= 'f')
            d = (uint32_t)(*s - 'a' + 10);
        else if (*s >= 'A' && *s <= 'F')
            d = (uint32_t)(*s - 'A' + 10);
        else
            return -1;

        if (val > 0x0FFFFFFFu)
            return -1;
        val = (val << 4) | d;
        ++digits;
        ++s;
    }

    if (digits == 0)
        return -1;
    *out = val;
    if (end_out != NULL)
        *end_out = s;
    return 0;
}

static int parse_dec_u32(const char *s, uint32_t *out)
{
    uint32_t val = 0u;
    int digits = 0;

    while (*s >= '0' && *s <= '9') {
        uint32_t d = (uint32_t)(*s - '0');
        if (val > (UINT32_MAX - d) / 10u)
            return -1;
        val = val * 10u + d;
        ++digits;
        ++s;
    }
    if (digits == 0 || *s != '\0')
        return -1;
    *out = val;
    return 0;
}

static void cmd_cpu(void)
{
    struct cpu_info info;

    cpu_detect(&info);
    kprintf("CPUID vendor : %s (max leaf 0x%x)\n", info.vendor, info.max_leaf);
    if (!info.has_cpuid)
        return;

    kprintf("Family/Model : %u / %u (stepping %u)\n",
            info.family, info.model, info.stepping);
    kprintf("Features     :");
    if (info.features_edx & CPU_FEAT_EDX_FPU)  kprintf(" FPU");
    if (info.features_edx & CPU_FEAT_EDX_TSC)  kprintf(" TSC");
    if (info.features_edx & CPU_FEAT_EDX_MSR)  kprintf(" MSR");
    if (info.features_edx & CPU_FEAT_EDX_PAE)  kprintf(" PAE");
    if (info.features_edx & CPU_FEAT_EDX_APIC) kprintf(" APIC");
    if (info.features_edx & CPU_FEAT_EDX_MMX)  kprintf(" MMX");
    if (info.features_edx & CPU_FEAT_EDX_SSE)  kprintf(" SSE");
    if (info.features_edx & CPU_FEAT_EDX_SSE2) kprintf(" SSE2");
    kprintf("\n");
}

static void cmd_mem(void)
{
    struct pmm_stats pmm;
    struct heap_stats heap;

    pmm_get_stats(&pmm);
    heap_get_stats(&heap);
    kprintf("Physical RAM : %u MiB (%u KiB)\n",
            pmm.total_kib / 1024u, pmm.total_kib);
    kprintf("PMM frames   : total=%u used=%u free=%u (4 KiB each)\n",
            pmm.total_frames, pmm.used_frames, pmm.free_frames);
    kprintf("Kernel heap  : total=%u used=%u free=%u bytes (blocks=%u, free=%u)\n",
            (uint32_t)heap.total_bytes, (uint32_t)heap.used_bytes,
            (uint32_t)heap.free_bytes, heap.block_count, heap.free_blocks);
    kprintf("Heap ops     : allocs=%u frees=%u\n",
            heap.alloc_count, heap.free_count);
}

static void cmd_paging(void)
{
    uint32_t phys = 0u;
    int ok = paging_virt_to_phys(0x000B8000u, &phys);

    kprintf("Paging       : %s\n", paging_is_enabled() ? "enabled (CR0.PG=1)" : "disabled");
    kprintf("CR3 (PD phys): 0x%08x\n", paging_cr3());
    kprintf("Identity map : 0x00000000 - 0x%08x (%u MiB)\n",
            paging_mapped_bytes(), paging_mapped_bytes() / (1024u * 1024u));
    if (ok == 0)
        kprintf("V->P check   : 0x000b8000 -> 0x%08x (VGA)\n", phys);
}

static void cmd_heaptest(void)
{
    void *a = kmalloc(128u);
    void *b = kmalloc(256u);
    void *c = kmalloc(64u);
    struct heap_stats hs;

    if (a == NULL || b == NULL || c == NULL) {
        kprintf("[FAIL] heaptest allocation failed\n");
        kfree(a);
        kfree(b);
        kfree(c);
        return;
    }

    memset(a, 0x11, 128u);
    memset(b, 0x22, 256u);
    memset(c, 0x33, 64u);
    kprintf("Allocated: a=%p b=%p c=%p\n", a, b, c);

    kfree(b);
    kfree(a);
    kfree(c);
    heap_get_stats(&hs);
    kprintf("After free & coalesce: blocks=%u free_blocks=%u free_bytes=%u\n",
            hs.block_count, hs.free_blocks, (uint32_t)hs.free_bytes);
}

static void cmd_hexdump(const char *args)
{
    uint32_t addr = 0u;
    uint32_t len = 64u;
    uint32_t mapped = paging_mapped_bytes();
    const char *rest = NULL;
    uint32_t off;

    args = skip_spaces(args);
    if (parse_hex_u32(args, &addr, &rest) != 0) {
        kprintf("Usage: hexdump <hex_addr> [len]\n");
        return;
    }

    rest = skip_spaces(rest);
    if (*rest != '\0') {
        if (parse_dec_u32(rest, &len) != 0 || len == 0u || len > 256u) {
            kprintf("Length must be 1..256 bytes.\n");
            return;
        }
    }

    if (addr >= mapped || len > mapped - addr) {
        kprintf("Address range outside identity-mapped RAM (0x00000000..0x%08x).\n",
                mapped);
        return;
    }

    for (off = 0u; off < len; off += 16u) {
        const uint8_t *p = (const uint8_t *)(uintptr_t)(addr + off);
        uint32_t i;
        uint32_t chunk = (len - off < 16u) ? (len - off) : 16u;

        kprintf("0x%08x: ", addr + off);
        for (i = 0u; i < 16u; ++i) {
            if (i < chunk)
                kprintf("%02x ", p[i]);
            else
                kprintf("   ");
        }
        kprintf(" |");
        for (i = 0u; i < chunk; ++i) {
            char ch = (p[i] >= 32u && p[i] <= 126u) ? (char)p[i] : '.';
            console_putc(ch);
        }
        kprintf("|\n");
    }
}

static void cmd_reboot(void)
{
    uint32_t spin;

    kprintf("Rebooting via 8042 controller...\n");
    cpu_cli();
    for (spin = 0u; spin < 100000u; ++spin) {
        if ((inb(0x64u) & 0x02u) == 0u)
            break;
    }
    outb(0x64u, 0xFEu);
    for (;;)
        cpu_hlt();
}

static void execute_command(const char *cmd)
{
    if (cmd[0] == '\0')
        return;

    if (strcmp(cmd, "help") == 0) {
        kprintf("Available commands:\n");
        kprintf("  help                Show this command reference\n");
        kprintf("  mem                 Physical RAM, PMM frames, and heap stats\n");
        kprintf("  cpu                 CPUID vendor, model, and feature flags\n");
        kprintf("  paging              CR3 and identity-mapped paging status\n");
        kprintf("  ticks               Raw PIT tick counter (100 Hz)\n");
        kprintf("  uptime              Formatted kernel uptime (MM:SS.cc)\n");
        kprintf("  heaptest            Verify kmalloc/kfree & coalescing\n");
        kprintf("  hexdump <addr> [n]  Inspect mapped memory (1..256 bytes)\n");
        kprintf("  echo <text>         Echo text back to VGA and COM1\n");
        kprintf("  clear               Clear the VGA console\n");
        kprintf("  reboot              Reset machine via 8042 controller\n");
        kprintf("  halt                Disable interrupts and halt CPU\n");
    } else if (strcmp(cmd, "mem") == 0) {
        cmd_mem();
    } else if (strcmp(cmd, "cpu") == 0) {
        cmd_cpu();
    } else if (strcmp(cmd, "paging") == 0) {
        cmd_paging();
    } else if (strcmp(cmd, "ticks") == 0) {
        kprintf("PIT ticks (100 Hz): %u\n", timer_ticks());
    } else if (strcmp(cmd, "uptime") == 0) {
        uint32_t t = timer_ticks();
        uint32_t secs = t / 100u;
        uint32_t mins = secs / 60u;
        kprintf("Uptime: %02u:%02u.%02u (%u ticks)\n",
                mins, secs % 60u, t % 100u, t);
    } else if (strcmp(cmd, "heaptest") == 0) {
        cmd_heaptest();
    } else if (strncmp(cmd, "hexdump", 7u) == 0 && (cmd[7] == ' ' || cmd[7] == '\0')) {
        cmd_hexdump(cmd + 7);
    } else if (strncmp(cmd, "echo ", 5u) == 0) {
        kprintf("%s\n", cmd + 5);
    } else if (strcmp(cmd, "echo") == 0) {
        kprintf("\n");
    } else if (strcmp(cmd, "clear") == 0) {
        console_clear();
    } else if (strcmp(cmd, "reboot") == 0) {
        cmd_reboot();
    } else if (strcmp(cmd, "halt") == 0) {
        kprintf("Halting CPU.\n");
        for (;;) {
            cpu_cli();
            cpu_hlt();
        }
    } else {
        kprintf("Unknown command: '%s' (type 'help')\n", cmd);
    }
}

void shell_run(void)
{
    char line[SHELL_LINE_MAX];
    uint32_t len = 0u;

    kprintf("\nType 'help' for commands.\nbaremetal32> ");

    for (;;) {
        char c;

        if (!read_input_char(&c)) {
            cpu_hlt();
            continue;
        }

        if (c == '\n') {
            console_putc('\n');
            line[len] = '\0';
            execute_command(line);
            len = 0u;
            kprintf("baremetal32> ");
        } else if (c == '\b') {
            if (len > 0u) {
                --len;
                console_putc('\b');
            }
        } else if (c >= ' ' && c <= '~') {
            if (len + 1u < SHELL_LINE_MAX) {
                line[len++] = c;
                console_putc(c);
            }
        }
    }
}

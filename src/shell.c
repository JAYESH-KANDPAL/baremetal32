#include "shell.h"
#include "console.h"
#include "io.h"
#include "keyboard.h"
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

static void execute_command(const char *cmd)
{
    if (cmd[0] == '\0')
        return;

    if (strcmp(cmd, "help") == 0) {
        kprintf("Commands: help, mem, ticks, echo <text>, clear, halt\n");
    } else if (strcmp(cmd, "mem") == 0) {
        struct pmm_stats stats;
        pmm_get_stats(&stats);
        kprintf("Physical RAM : %u MiB (%u KiB)\n",
                stats.total_kib / 1024u, stats.total_kib);
        kprintf("Frames (4KiB): total=%u used=%u free=%u\n",
                stats.total_frames, stats.used_frames, stats.free_frames);
    } else if (strcmp(cmd, "ticks") == 0) {
        kprintf("PIT ticks (100 Hz): %u\n", timer_ticks());
    } else if (strncmp(cmd, "echo ", 5u) == 0) {
        kprintf("%s\n", cmd + 5);
    } else if (strcmp(cmd, "echo") == 0) {
        kprintf("\n");
    } else if (strcmp(cmd, "clear") == 0) {
        console_clear();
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

    kprintf("\nbaremetal32> ");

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

#ifndef BAREMETAL32_CONSOLE_H
#define BAREMETAL32_CONSOLE_H

#include <stdint.h>

void console_init(void);
void console_clear(void);
void console_set_color(uint8_t foreground, uint8_t background);
void console_putc(char c);
void console_write(const char *text);
void kprintf(const char *format, ...);

#endif

#include "console.h"
#include "fmt.h"
#include "io.h"
#include "serial.h"
#include <stdarg.h>
#include <stddef.h>

#define VGA_WIDTH  80u
#define VGA_HEIGHT 25u
#define VGA_MEMORY ((volatile uint16_t *)0xB8000u)

static uint32_t cursor_row;
static uint32_t cursor_column;
static uint8_t text_color = 0x07u;

static uint8_t make_color(uint8_t foreground, uint8_t background)
{
    return (uint8_t)((background << 4) | (foreground & 0x0Fu));
}

static uint16_t make_entry(char c, uint8_t color)
{
    return (uint16_t)((uint8_t)c | ((uint16_t)color << 8));
}

static void update_hardware_cursor(void)
{
    uint16_t position = (uint16_t)(cursor_row * VGA_WIDTH + cursor_column);

    outb(0x3D4u, 0x0Fu);
    outb(0x3D5u, (uint8_t)(position & 0xFFu));
    outb(0x3D4u, 0x0Eu);
    outb(0x3D5u, (uint8_t)((position >> 8) & 0xFFu));
}

static void scroll_if_needed(void)
{
    uint32_t row;
    uint32_t column;

    if (cursor_row < VGA_HEIGHT)
        return;

    for (row = 1u; row < VGA_HEIGHT; ++row) {
        for (column = 0u; column < VGA_WIDTH; ++column) {
            VGA_MEMORY[(row - 1u) * VGA_WIDTH + column] =
                VGA_MEMORY[row * VGA_WIDTH + column];
        }
    }

    for (column = 0u; column < VGA_WIDTH; ++column) {
        VGA_MEMORY[(VGA_HEIGHT - 1u) * VGA_WIDTH + column] =
            make_entry(' ', text_color);
    }

    cursor_row = VGA_HEIGHT - 1u;
}

void console_set_color(uint8_t foreground, uint8_t background)
{
    text_color = make_color(foreground, background);
}

void console_clear(void)
{
    uint32_t i;

    for (i = 0u; i < VGA_WIDTH * VGA_HEIGHT; ++i)
        VGA_MEMORY[i] = make_entry(' ', text_color);

    cursor_row = 0u;
    cursor_column = 0u;
    update_hardware_cursor();
}

void console_init(void)
{
    text_color = make_color(7u, 0u); /* Light gray on black. */
    console_clear();
}

void console_putc(char c)
{
    serial_putc(c);

    switch (c) {
    case '\n':
        cursor_column = 0u;
        ++cursor_row;
        break;
    case '\r':
        cursor_column = 0u;
        break;
    case '\b':
        if (cursor_column > 0u) {
            --cursor_column;
            VGA_MEMORY[cursor_row * VGA_WIDTH + cursor_column] =
                make_entry(' ', text_color);
        }
        break;
    case '\t':
        do {
            console_putc(' ');
        } while ((cursor_column % 4u) != 0u);
        return;
    default:
        VGA_MEMORY[cursor_row * VGA_WIDTH + cursor_column] =
            make_entry(c, text_color);
        ++cursor_column;
        if (cursor_column >= VGA_WIDTH) {
            cursor_column = 0u;
            ++cursor_row;
        }
        break;
    }

    scroll_if_needed();
    update_hardware_cursor();
}

void console_write(const char *text)
{
    if (text == NULL)
        return;

    while (*text != '\0')
        console_putc(*text++);
}

static void kprintf_putc(char c, void *ctx)
{
    (void)ctx;
    console_putc(c);
}

void kprintf(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    fmt_vprintf(kprintf_putc, NULL, format, args);
    va_end(args);
}

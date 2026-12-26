#include "keyboard.h"
#include "idt.h"
#include "io.h"
#include <stdint.h>

#define KBD_DATA_PORT 0x60u
#define KBD_BUF_SIZE  128u

static volatile char kbd_buf[KBD_BUF_SIZE];
static volatile uint32_t kbd_head;
static volatile uint32_t kbd_tail;
static int shift_held;
static int extended_prefix;

static const char scancode_normal[128] = {
    0,   27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0,   'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
    0,   '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0,
    '*', 0,   ' '
};

static const char scancode_shifted[128] = {
    0,   27, '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
    '\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n',
    0,   'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~',
    0,   '|', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0,
    '*', 0,   ' '
};

static void kbd_push(char c)
{
    uint32_t next = (kbd_head + 1u) % KBD_BUF_SIZE;

    if (next != kbd_tail) {
        kbd_buf[kbd_head] = c;
        kbd_head = next;
    }
}

static void keyboard_irq_handler(const struct registers *regs)
{
    uint8_t scancode = inb(KBD_DATA_PORT);
    (void)regs;

    if (scancode == 0xE0u) {
        extended_prefix = 1;
        return;
    }
    if (extended_prefix) {
        extended_prefix = 0;
        return;
    }

    if (scancode == 0x2Au || scancode == 0x36u) {
        shift_held = 1;
        return;
    }
    if (scancode == 0xAAu || scancode == 0xB6u) {
        shift_held = 0;
        return;
    }
    if ((scancode & 0x80u) != 0u)
        return;

    if (scancode < 128u) {
        char c = shift_held ? scancode_shifted[scancode]
                            : scancode_normal[scancode];
        if (c != 0)
            kbd_push(c);
    }
}

void keyboard_init(void)
{
    kbd_head = 0u;
    kbd_tail = 0u;
    shift_held = 0;
    extended_prefix = 0;
    isr_register_handler((uint8_t)(IDT_VECTOR_IRQ_BASE + 1u),
                         keyboard_irq_handler);
}

int keyboard_try_getc(char *out)
{
    if (out == 0 || kbd_tail == kbd_head)
        return 0;

    *out = kbd_buf[kbd_tail];
    kbd_tail = (kbd_tail + 1u) % KBD_BUF_SIZE;
    return 1;
}

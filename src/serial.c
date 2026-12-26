#include "serial.h"
#include "io.h"
#include <stdint.h>

#define COM1_PORT 0x3F8u

static int serial_ready;

static int serial_tx_empty(void)
{
    return (inb((uint16_t)(COM1_PORT + 5u)) & 0x20u) != 0;
}

void serial_init(void)
{
    outb((uint16_t)(COM1_PORT + 1u), 0x00u); /* Disable UART interrupts. */
    outb((uint16_t)(COM1_PORT + 3u), 0x80u); /* Enable DLAB to set baud divisor. */
    outb((uint16_t)(COM1_PORT + 0u), 0x01u); /* Divisor = 1 (115200 baud). */
    outb((uint16_t)(COM1_PORT + 1u), 0x00u);
    outb((uint16_t)(COM1_PORT + 3u), 0x03u); /* 8 bits, no parity, 1 stop bit. */
    outb((uint16_t)(COM1_PORT + 2u), 0xC7u); /* Enable and clear 14-byte FIFO. */
    outb((uint16_t)(COM1_PORT + 4u), 0x0Bu); /* IRQs enabled, RTS/DSR set. */
    serial_ready = 1;
}

void serial_putc(char c)
{
    uint32_t spin = 100000u;

    if (!serial_ready)
        return;

    if (c == '\n')
        serial_putc('\r');

    while (!serial_tx_empty() && spin > 0u)
        --spin;

    outb((uint16_t)COM1_PORT, (uint8_t)c);
}

void serial_write(const char *text)
{
    if (text == 0)
        return;

    while (*text != '\0')
        serial_putc(*text++);
}

int serial_try_getc(char *out)
{
    if (!serial_ready || out == 0)
        return 0;

    if ((inb((uint16_t)(COM1_PORT + 5u)) & 0x01u) == 0u)
        return 0;

    *out = (char)inb((uint16_t)COM1_PORT);
    return 1;
}

#ifndef BAREMETAL32_IO_H
#define BAREMETAL32_IO_H

#include <stdint.h>

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void io_wait(void)
{
    /* Port 0x80 is unused after POST and provides a ~1 us I/O delay. */
    outb(0x80, 0);
}

static inline void cpu_cli(void)
{
    __asm__ volatile ("cli" : : : "memory");
}

static inline void cpu_sti(void)
{
    __asm__ volatile ("sti" : : : "memory");
}

static inline void cpu_hlt(void)
{
    __asm__ volatile ("hlt");
}

#if defined(__i386__)
static inline uint32_t read_cr0(void)
{
    uint32_t val;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(val));
    return val;
}

static inline void write_cr0(uint32_t val)
{
    __asm__ volatile ("mov %0, %%cr0" : : "r"(val) : "memory");
}

static inline uint32_t read_cr2(void)
{
    uint32_t val;
    __asm__ volatile ("mov %%cr2, %0" : "=r"(val));
    return val;
}

static inline uint32_t read_cr3(void)
{
    uint32_t val;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(val));
    return val;
}

static inline void write_cr3(uint32_t val)
{
    __asm__ volatile ("mov %0, %%cr3" : : "r"(val) : "memory");
}
#endif

#endif

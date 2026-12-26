#include "timer.h"
#include "idt.h"
#include "io.h"
#include <stdint.h>

#define PIT_BASE_HZ 1193180u
#define PIT_CHANNEL0 0x40u
#define PIT_COMMAND  0x43u

static volatile uint32_t ticks;

static void timer_irq_handler(const struct registers *regs)
{
    (void)regs;
    ++ticks;
}

void timer_init(uint32_t frequency_hz)
{
    uint32_t divisor;

    if (frequency_hz == 0u)
        frequency_hz = 100u;

    divisor = PIT_BASE_HZ / frequency_hz;
    if (divisor == 0u)
        divisor = 1u;
    if (divisor > 0xFFFFu)
        divisor = 0xFFFFu;

    ticks = 0u;
    isr_register_handler((uint8_t)IDT_VECTOR_IRQ_BASE, timer_irq_handler);

    outb(PIT_COMMAND, 0x36u); /* Channel 0, lobyte/hibyte, rate generator. */
    outb(PIT_CHANNEL0, (uint8_t)(divisor & 0xFFu));
    outb(PIT_CHANNEL0, (uint8_t)((divisor >> 8) & 0xFFu));
}

uint32_t timer_ticks(void)
{
    return ticks;
}

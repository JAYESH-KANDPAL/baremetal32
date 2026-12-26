#ifndef BAREMETAL32_IDT_H
#define BAREMETAL32_IDT_H

#include <stdint.h>

#define IDT_VECTOR_IRQ_BASE 32u

struct registers {
    uint32_t ds;
    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    uint32_t esp_dummy;
    uint32_t ebx;
    uint32_t edx;
    uint32_t ecx;
    uint32_t eax;
    uint32_t int_no;
    uint32_t err_code;
    uint32_t eip;
    uint32_t cs;
    uint32_t eflags;
    /* Valid only on inter-privilege-level transitions. */
    uint32_t useresp;
    uint32_t ss;
} __attribute__((packed));

typedef void (*isr_handler_t)(const struct registers *regs);

void idt_init(void);
void isr_register_handler(uint8_t vector, isr_handler_t handler);

#endif

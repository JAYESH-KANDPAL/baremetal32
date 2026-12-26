#include "idt.h"
#include "console.h"
#include "gdt.h"
#include "io.h"
#include "string.h"
#include <stddef.h>

#define PIC1_COMMAND 0x20u
#define PIC1_DATA    0x21u
#define PIC2_COMMAND 0xA0u
#define PIC2_DATA    0xA1u
#define PIC_EOI      0x20u
#define PIC_READ_ISR 0x0Bu

struct idt_entry {
    uint16_t base_low;
    uint16_t selector;
    uint8_t zero;
    uint8_t flags;
    uint16_t base_high;
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

extern void idt_flush(uint32_t idt_ptr_addr);

extern void isr0(void);  extern void isr1(void);  extern void isr2(void);  extern void isr3(void);
extern void isr4(void);  extern void isr5(void);  extern void isr6(void);  extern void isr7(void);
extern void isr8(void);  extern void isr9(void);  extern void isr10(void); extern void isr11(void);
extern void isr12(void); extern void isr13(void); extern void isr14(void); extern void isr15(void);
extern void isr16(void); extern void isr17(void); extern void isr18(void); extern void isr19(void);
extern void isr20(void); extern void isr21(void); extern void isr22(void); extern void isr23(void);
extern void isr24(void); extern void isr25(void); extern void isr26(void); extern void isr27(void);
extern void isr28(void); extern void isr29(void); extern void isr30(void); extern void isr31(void);

extern void irq0(void);  extern void irq1(void);  extern void irq2(void);  extern void irq3(void);
extern void irq4(void);  extern void irq5(void);  extern void irq6(void);  extern void irq7(void);
extern void irq8(void);  extern void irq9(void);  extern void irq10(void); extern void irq11(void);
extern void irq12(void); extern void irq13(void); extern void irq14(void); extern void irq15(void);

static struct idt_entry idt_entries[256];
static struct idt_ptr idt_descriptor;
static isr_handler_t handlers[256];

static const char *const exception_names[32] = {
    "Divide Error", "Debug", "Non-Maskable Interrupt", "Breakpoint",
    "Overflow", "Bound Range Exceeded", "Invalid Opcode", "Device Not Available",
    "Double Fault", "Coprocessor Segment Overrun", "Invalid TSS", "Segment Not Present",
    "Stack-Segment Fault", "General Protection Fault", "Page Fault", "Reserved",
    "x87 Floating-Point Exception", "Alignment Check", "Machine Check", "SIMD Exception",
    "Virtualization Exception", "Control Protection", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved",
    "Hypervisor Injection", "VMM Communication", "Security Exception", "Reserved"
};

static uint8_t pic_read_isr(uint16_t cmd_port)
{
    outb(cmd_port, PIC_READ_ISR);
    return inb(cmd_port);
}

static void idt_set_gate(uint8_t num, uint32_t base, uint16_t selector, uint8_t flags)
{
    idt_entries[num].base_low = (uint16_t)(base & 0xFFFFu);
    idt_entries[num].base_high = (uint16_t)((base >> 16) & 0xFFFFu);
    idt_entries[num].selector = selector;
    idt_entries[num].zero = 0u;
    idt_entries[num].flags = flags;
}

static void pic_remap(void)
{
    outb(PIC1_COMMAND, 0x11u);
    io_wait();
    outb(PIC2_COMMAND, 0x11u);
    io_wait();

    outb(PIC1_DATA, (uint8_t)IDT_VECTOR_IRQ_BASE);
    io_wait();
    outb(PIC2_DATA, (uint8_t)(IDT_VECTOR_IRQ_BASE + 8u));
    io_wait();

    outb(PIC1_DATA, 0x04u);
    io_wait();
    outb(PIC2_DATA, 0x02u);
    io_wait();

    outb(PIC1_DATA, 0x01u);
    io_wait();
    outb(PIC2_DATA, 0x01u);
    io_wait();

    /* Unmask IRQ0 (PIT) and IRQ1 (PS/2 keyboard); mask remaining lines. */
    outb(PIC1_DATA, 0xFCu);
    outb(PIC2_DATA, 0xFFu);
}

void idt_init(void)
{
    typedef void (*stub_fn)(void);
    static const stub_fn isr_stubs[32] = {
        isr0, isr1, isr2, isr3, isr4, isr5, isr6, isr7,
        isr8, isr9, isr10, isr11, isr12, isr13, isr14, isr15,
        isr16, isr17, isr18, isr19, isr20, isr21, isr22, isr23,
        isr24, isr25, isr26, isr27, isr28, isr29, isr30, isr31
    };
    static const stub_fn irq_stubs[16] = {
        irq0, irq1, irq2, irq3, irq4, irq5, irq6, irq7,
        irq8, irq9, irq10, irq11, irq12, irq13, irq14, irq15
    };
    uint32_t i;

    memset(idt_entries, 0, sizeof(idt_entries));
    memset(handlers, 0, sizeof(handlers));

    pic_remap();

    for (i = 0u; i < 32u; ++i)
        idt_set_gate((uint8_t)i, (uint32_t)isr_stubs[i], GDT_KERNEL_CODE_SELECTOR, 0x8Eu);

    for (i = 0u; i < 16u; ++i) {
        idt_set_gate((uint8_t)(IDT_VECTOR_IRQ_BASE + i),
                     (uint32_t)irq_stubs[i],
                     GDT_KERNEL_CODE_SELECTOR,
                     0x8Eu);
    }

    idt_descriptor.limit = (uint16_t)(sizeof(idt_entries) - 1u);
    idt_descriptor.base = (uint32_t)&idt_entries;
    idt_flush((uint32_t)&idt_descriptor);
}

void isr_register_handler(uint8_t vector, isr_handler_t handler)
{
    handlers[vector] = handler;
}

void isr_dispatch(const struct registers *regs)
{
    uint32_t vec = regs->int_no;

    if (vec >= IDT_VECTOR_IRQ_BASE && vec < IDT_VECTOR_IRQ_BASE + 16u) {
        uint32_t irq = vec - IDT_VECTOR_IRQ_BASE;

        /* Filter spurious IRQ7/IRQ15 by checking the 8259 In-Service Register. */
        if (irq == 7u && (pic_read_isr(PIC1_COMMAND) & 0x80u) == 0u)
            return;
        if (irq == 15u && (pic_read_isr(PIC2_COMMAND) & 0x80u) == 0u) {
            outb(PIC1_COMMAND, PIC_EOI);
            return;
        }

        if (irq >= 8u)
            outb(PIC2_COMMAND, PIC_EOI);
        outb(PIC1_COMMAND, PIC_EOI);
    }

    if (vec < 256u && handlers[vec] != NULL) {
        handlers[vec](regs);
        return;
    }

    if (vec < 32u) {
        console_set_color(12u, 0u);
        kprintf("\n[KERNEL PANIC] CPU Exception #%u (%s)\n",
                vec, exception_names[vec]);
        console_set_color(7u, 0u);
        kprintf("  err_code=0x%08x  eip=0x%08x  cs=0x%04x  eflags=0x%08x\n",
                regs->err_code, regs->eip, regs->cs, regs->eflags);
        kprintf("  eax=0x%08x  ebx=0x%08x  ecx=0x%08x  edx=0x%08x\n",
                regs->eax, regs->ebx, regs->ecx, regs->edx);
        kprintf("  esi=0x%08x  edi=0x%08x  ebp=0x%08x  ds=0x%04x\n",
                regs->esi, regs->edi, regs->ebp, regs->ds);
        for (;;) {
            cpu_cli();
            cpu_hlt();
        }
    }
}

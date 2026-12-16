/* Reload GDTR and segment registers for flat 32-bit protected mode. */
.section .text
.global gdt_flush
.type gdt_flush, @function

gdt_flush:
    mov 4(%esp), %eax
    lgdt (%eax)

    mov $0x10, %ax              /* Kernel data segment selector. */
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    mov %ax, %ss

    ljmp $0x08, $.flush         /* Far jump reloads CS to kernel code (0x08). */
.flush:
    ret
.size gdt_flush, . - gdt_flush

.section .note.GNU-stack,"",@progbits

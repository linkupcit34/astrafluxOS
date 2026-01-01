.section .text
.code64
.global kernel_entry
kernel_entry:
    /* load 0 into all data segment registers */
    mov $0x0, %ax
    mov %ax, %ss
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs

    /* RDI and RSI already contain magic and addr from boot.s */
    /* call the kernel main */
    call kernel_main

    /* halt the CPU */
halt:
    hlt
    jmp halt

.section .data
.align 16
.global gdt64
gdt64:
    .quad 0x0000000000000000          /* Null Descriptor */
    .quad 0x00AF9A000000FFFF          /* Code Segment (Kernel): Base 0, Limit FFFFF, P=1, DPL=0, S=1, Type=A, G=1, L=1 */
    .quad 0x00CF92000000FFFF          /* Data Segment (Kernel): Base 0, Limit FFFFF, P=1, DPL=0, S=1, Type=2, G=1, D=1 */
    .quad 0x00CFF2000000FFFF          /* Data Segment (User):   Base 0, Limit FFFFF, P=1, DPL=3, S=1, Type=2, G=1, D=1 */
    .quad 0x00AFFA000000FFFF          /* Code Segment (User):   Base 0, Limit FFFFF, P=1, DPL=3, S=1, Type=A, G=1, L=1 */
.global gdt64_end
gdt64_end:

.section .text
.code64
.global load_gdt

/* Serial debug macro for 64-bit */
.macro debug_char_64 char
    mov $\char, %al
    mov $0x3f8, %dx
    out %al, %dx
.endm

load_gdt:
    lgdt (%rdi)
    
    /* Long jump to reload CS first */
    pushq $0x08              /* New CS */
    leaq .reload_cs(%rip), %rax
    pushq %rax               /* New RIP */
    lretq

.reload_cs:
    /* Reload other segments with 0x10 (Kernel Data) */
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    /* fs and gs should be 0 unless used for TLS */
    xor %ax, %ax
    mov %ax, %fs
    mov %ax, %gs
    ret

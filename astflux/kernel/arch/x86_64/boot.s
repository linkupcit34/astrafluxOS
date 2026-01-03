.section .mboot, "a"
.align 8
multiboot_header:
    /* Multiboot 2 header */
    .long 0xe85250d6                /* magic */
    .long 0                         /* architecture: 32-bit (protected) mode of i386 */
    .long multiboot_header_end - multiboot_header /* header_length */
    .long -(0xe85250d6 + 0 + (multiboot_header_end - multiboot_header)) /* checksum */

    /* Multiboot 2 framebuffer tag */
    .align 8
    .short 5                        /* type: framebuffer */
    .short 0                        /* flags: 0 */
    .long 20                        /* size: 20 */
    .long 1024                      /* width */
    .long 768                       /* height */
    .long 32                        /* depth */

    /* Multiboot 2 tags end */
    .align 8
    .short 0, 0                     /* type: end, flags: 0 */
    .long 8                         /* size: 8 */
multiboot_header_end:

.align 4
multiboot1_header:
    .long 0x1BADB002                /* magic */
    .long 0x00000807                /* flags: ALIGN + MEMINFO + VIDEO + GRAPHICS */
    .long -(0x1BADB002 + 0x00000807) /* checksum */
    .long 0, 0, 0, 0, 0             /* header_addr, load_addr, load_end_addr, bss_end_addr, entry_addr */
    .long 0                         /* mode_type: 0 = linear */
    .long 1024                      /* width */
    .long 768                       /* height */
    .long 32                        /* depth */

.section .text
.code32
.global _start

/* Early serial debug macro */
.macro debug_char char
    movb $\char, %al
    movw $0x3f8, %dx
    outb %al, %dx
.endm

_start:
    cli
    mov %eax, %ebp
    mov %ebx, %esi

    debug_char 'A'
    
    /* Zero BSS */
    mov $bss_start, %edi
    mov $bss_end, %ecx
    sub %edi, %ecx
    xor %eax, %eax
    rep stosb

    debug_char 'B'

    /* Setup stack */
    mov $stack_top, %esp

    debug_char 'M'
    
    debug_char 'C'
    call check_cpuid
    debug_char 'D'
    call check_long_mode
    debug_char 'E'

    call setup_page_tables
    debug_char 'F'
    call enable_paging
    debug_char 'G'

    /* load the 64-bit GDT */
    mov $gdt64_ptr_boot, %eax
    lgdt (%eax)
    debug_char 'H'

    /* Transition to 64-bit mode using lret */
    pushl $0x08
    pushl $kernel_entry
    lretl

.code64
kernel_entry:
    /* Move multiboot info to RDI and RSI (SysV ABI) */
    mov %ebp, %edi
    mov %esi, %esi

    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    mov %ax, %ss

    /* Call kernel_main */
    /* Arguments already in RDI and RSI */
    call kernel_main

    hlt

.code32
check_multiboot:
    cmp $0x2BADB002, %edi
    jne .no_multiboot
    ret
.no_multiboot:
    mov $'0', %al
    jmp error

check_cpuid:
    pushfl
    pop %eax
    mov %eax, %ecx
    xor $1 << 21, %eax
    push %eax
    popfl
    pushfl
    pop %eax
    push %ecx
    popfl
    cmp %eax, %ecx
    je .no_cpuid
    ret
.no_cpuid:
    mov $'1', %al
    jmp error

check_long_mode:
    mov $0x80000000, %eax
    cpuid
    cmp $0x80000001, %eax
    jb .no_long_mode
    mov $0x80000001, %eax
    cpuid
    test $1 << 29, %edx
    jz .no_long_mode
    ret
.no_long_mode:
    mov $'2', %al
    jmp error

setup_page_tables:
    /* Zero out page tables */
    movl $p4_table, %edi
    movl $4096, %ecx
    xorl %eax, %eax
    rep stosb

    movl $p3_table, %edi
    movl $4096, %ecx
    rep stosb

    movl $p2_table, %edi
    movl $4096, %ecx
    rep stosb

    /* Identity map the first 1GB using 2MB pages */
    /* p4_table[0] = p3_table | 3 */
    movl $p3_table, %eax
    orl $0b11, %eax
    movl $p4_table, %ebx
    movl %eax, (%ebx)
    movl $0, 4(%ebx)

    /* p3_table[0] = p2_table | 3 */
    movl $p2_table, %eax
    orl $0b11, %eax
    movl $p3_table, %ebx
    movl %eax, (%ebx)
    movl $0, 4(%ebx)

    movl $0, %ecx /* counter */
.map_p2_table:
    /* p2_table[ecx] = (ecx * 2MB) | 0x83 */
    movl $0x200000, %eax
    mull %ecx
    orl $0b10000011, %eax /* present + writable + huge */
    
    /* Calculate address: p2_table + ecx * 8 */
    movl $p2_table, %ebx
    leal (%ebx, %ecx, 8), %edx
    movl %eax, (%edx)
    /* Upper 32 bits of entry are 0 (since address < 4GB) */
    movl $0, 4(%edx)

    incl %ecx
    cmpl $512, %ecx
    jne .map_p2_table
    ret

enable_paging:
    movl $p4_table, %eax
    movl %eax, %cr3

    movl %cr4, %eax
    orl $1 << 5, %eax
    movl %eax, %cr4

    movl $0xC0000080, %ecx
    rdmsr
    orl $1 << 8, %eax
    wrmsr

    movl %cr0, %eax
    orl $1 << 31, %eax
    movl %eax, %cr0
    ret

error:
    /* Output 'X' then error code to serial */
    push %eax
    debug_char 'X'
    pop %eax
    movw $0x3f8, %dx
    outb %al, %dx

    /* VGA text mode error message */
    movl $0xb8000, %ebx
    movl $0x4f524f45, (%ebx)     /* "ER" */
    movl $0x4f3a4f52, 4(%ebx)    /* "R:" */
    movl $0x4f204f20, 8(%ebx)    /* "  " */
    movb %al, 10(%ebx)           /* code */
    hlt

.section .data
.align 8

.section .bss
.align 4096
p4_table:
    .skip 4096
p3_table:
    .skip 4096
p2_table:
    .skip 4096
stack_bottom:
    .skip 16384 /* 16KB stack */
stack_top:

.section .rodata
.align 8
gdt64_boot:
    .quad 0 /* zero entry */
    .quad (1<<43) | (1<<44) | (1<<47) | (1<<53) /* kernel code segment (0x08) */
    .quad (1<<44) | (1<<47) | (1<<41)           /* kernel data segment (0x10) */
    .quad (1<<44) | (1<<47) | (1<<41) | (3<<45) /* user data segment (0x18) DPL=3 */
    .quad (1<<43) | (1<<44) | (1<<47) | (1<<53) | (3<<45) /* user code segment (0x20) DPL=3 */
gdt64_ptr_boot:
    .short . - gdt64_boot - 1
    .long gdt64_boot

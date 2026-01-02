.section .text
.code64

.global idt_load
idt_load:
    lidt (%rdi)
    ret

/* Exception stubs */
.macro exception_stub name, num, code
.global asm_\name
asm_\name:
    .if \code == 0
        pushq $0
    .endif
    pushq $\num
    jmp exception_common_stub
.endm

.extern exception_handler
exception_common_stub:
    push %rax
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %r8
    push %r9
    push %r10
    push %r11
    push %rbx
    push %rbp
    push %r12
    push %r13
    push %r14
    push %r15

    mov %rsp, %rdi     /* First argument: pointer to frame */
    call exception_handler

    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %rbp
    pop %rbx
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rax

    add $16, %rsp
    iretq

exception_stub exc_divide_by_zero, 0, 0
exception_stub exc_debug, 1, 0
exception_stub exc_non_maskable_interrupt, 2, 0
exception_stub exc_breakpoint, 3, 0
exception_stub exc_overflow, 4, 0
exception_stub exc_bound_range_exceeded, 5, 0
exception_stub exc_invalid_opcode, 6, 0
exception_stub exc_device_not_available, 7, 0
exception_stub exc_double_fault, 8, 1
exception_stub exc_invalid_tss, 10, 1
exception_stub exc_segment_not_present, 11, 1
exception_stub exc_stack_segment_fault, 12, 1
exception_stub exc_general_protection_fault, 13, 1
exception_stub exc_page_fault, 14, 1
exception_stub exc_floating_point_error, 16, 0
exception_stub exc_alignment_check, 17, 1
exception_stub exc_machine_check, 18, 0
exception_stub exc_simd_floating_point_exception, 19, 0
exception_stub exc_virtualization_exception, 20, 0
exception_stub exc_security_exception, 21, 1

/* IRQ stubs */
.macro irq_stub name, num
.global asm_\name
asm_\name:
    pushq $0
    pushq $\num
    jmp irq_common_stub
.endm

irq_stub irq0, 32
irq_stub irq1, 33
irq_stub irq2, 34
irq_stub irq3, 35
irq_stub irq4, 36
irq_stub irq5, 37
irq_stub irq6, 38
irq_stub irq7, 39
irq_stub irq8, 40
irq_stub irq9, 41
irq_stub irq10, 42
irq_stub irq11, 43
irq_stub irq12, 44
irq_stub irq13, 45
irq_stub irq14, 46
irq_stub irq15, 47

.extern irq_handler
irq_common_stub:
    push %rax
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %r8
    push %r9
    push %r10
    push %r11
    push %rbx
    push %rbp
    push %r12
    push %r13
    push %r14
    push %r15

    mov %rsp, %rdi     /* First argument: pointer to frame */
    call irq_handler
    mov %rax, %rsp     /* Use returned RSP for task switching */

    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %rbp
    pop %rbx
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rax

    add $16, %rsp
    iretq

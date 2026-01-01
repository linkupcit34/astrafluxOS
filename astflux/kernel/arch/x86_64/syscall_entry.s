.section .text
.code64

.global syscall_entry
.extern syscall_handler

syscall_entry:
    /*
     * SYSCALL saves RIP into RCX and RFLAGS into R11.
     * It switches CS/SS to those in MSR_STAR.
     * Stack is still the user stack!
     */
    
    // For now, we are in kernel threads, so stack is already kernel stack.
    // In future, we will need to swap GS to get kernel stack pointer.
    
    push %rax
    push %rdi
    push %rsi
    push %rdx
    push %r9
    push %r8
    push %r10
    push %rcx
    push %r11

    mov %rsp, %rdi     /* First argument: pointer to frame */
    call syscall_handler

    pop %r11
    pop %rcx
    pop %r10
    pop %r8
    pop %r9
    pop %rdx
    pop %rsi
    pop %rdi
    // RAX is return value from syscall_handler

    sysretq

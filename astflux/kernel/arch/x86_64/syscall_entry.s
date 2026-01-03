.section .text
.code64

.global syscall_entry
.extern syscall_handler
.extern tss

syscall_entry:
    /*
     * SYSCALL saves RIP into RCX and RFLAGS into R11.
     * It switches CS/SS to those in MSR_STAR.
     * Stack is still the user stack! We must switch to kernel stack.
     */
    
    // Save user RSP in a temporary location
    // Since we don't have multi-core yet, a global is fine.
    mov %rsp, syscall_user_rsp(%rip)
    
    // Switch to kernel stack from TSS (rsp0 is at offset 4)
    mov tss+4(%rip), %rsp
    
    // Now we are on kernel stack.
    // Push a frame that matches syscall_regs_t
    pushq syscall_user_rsp(%rip)  /* Saved user RSP */
    push %rbp
    push %rax
    push %rdi
    push %rsi
    push %rdx
    push %r10
    push %r9
    push %r8
    push %rcx
    push %r11
    push %rbx
    push %r12
    push %r13
    push %r14
    push %r15
    
    mov %rsp, %rdi     /* First argument: pointer to frame */
    call syscall_handler

    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %rbx
    pop %r11
    pop %rcx
    pop %r8
    pop %r9
    pop %r10
    pop %rdx
    pop %rsi
    pop %rdi
    // RAX is return value from syscall_handler
    add $8, %rsp       /* Skip original RAX */
    pop %rbp
    pop %rsp           /* Restore user RSP (might be updated by exec) */

    sysretq

.section .data
.global syscall_user_rsp
syscall_user_rsp: .quad 0

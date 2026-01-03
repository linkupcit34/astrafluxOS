#ifndef SYSCALL_H
#define SYSCALL_H

#include <stdint.h>

/**
 * @brief Registers saved during syscall entry.
 */
typedef struct syscall_regs {
    uint64_t r15;
    uint64_t r14;
    uint64_t r13;
    uint64_t r12;
    uint64_t rbx;
    uint64_t r11; // Saved rflags
    uint64_t rcx; // Saved rip
    uint64_t r8;  // Arg 5
    uint64_t r9;  // Arg 6
    uint64_t r10; // Arg 4
    uint64_t rdx; // Arg 3
    uint64_t rsi; // Arg 2
    uint64_t rdi; // Arg 1
    uint64_t rax; // Syscall number
    uint64_t rbp;
    uint64_t rsp; // Saved user RSP
} syscall_regs_t;

/**
 * @brief Initializes the SYSCALL/SYSRET mechanism.
 */
void syscall_init(void);

uint64_t sys_brk(uint64_t new_brk);

#endif

#ifndef TASK_H
#define TASK_H

#include <stdint.h>
#include "arch/x86_64/idt.h"
#include "fs/vfs.h"

#define TASK_STACK_SIZE 0x4000 // 16 KB

typedef enum {
    TASK_READY,
    TASK_RUNNING,
    TASK_BLOCKED,
    TASK_TERMINATED
} task_state_t;

typedef struct task {
    uint32_t id;
    uint64_t rsp;          // Saved stack pointer
    task_state_t state;
    struct task* next;
    void* stack_base;      // For freeing later
    uint64_t* pml4;        // Address space
    vfs_node_t* fd_table[VFS_MAX_FILES];
} task_t;

typedef struct {
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
} user_context_t;

/**
 * @brief Switch to Ring 3 and execute user code.
 */
void task_switch_to_user(void (*entry)());

/**
 * @brief Initializes the multitasking system.
 */
void task_init();

/**
 * @brief Creates a new kernel task.
 * @param entry Function pointer to the task's entry point.
 * @return Pointer to the created task structure.
 */
task_t* task_create(void (*entry)());

/**
 * @brief Creates a new user task (ELF process).
 */
task_t* task_create_user(uint64_t entry, uint64_t stack_top, uint64_t* pml4);

/**
 * @brief The scheduler. Picks the next task to run.
 * @param current_rsp The current stack pointer (to be saved).
 * @return The stack pointer of the next task.
 */
uint64_t schedule(uint64_t current_rsp);

/**
 * @brief Voluntary task yield.
 */
void task_yield();

/**
 * @brief Returns the current running task.
 */
task_t* task_get_current(void);

#endif

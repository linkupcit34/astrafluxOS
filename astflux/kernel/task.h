#ifndef TASK_H
#define TASK_H

#include <stdint.h>
#include "arch/x86_64/idt.h"
#include "fs/vfs.h"
#include "signal.h"

#define TASK_STACK_SIZE 0x4000 // 16 KB

typedef enum {
    TASK_READY,
    TASK_RUNNING,
    TASK_BLOCKED,
    TASK_STOPPED,
    TASK_ZOMBIE,
    TASK_DEAD
} task_state_t;

struct tty;

typedef struct {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iopb_offset;
} __attribute__((packed)) tss_t;

typedef struct task_node {
    struct task* task;
    struct task_node* next;
} task_node_t;

typedef struct {
    task_node_t* head;
    task_node_t* tail;
} wait_queue_t;

typedef struct task {
    uint32_t id;
    uint64_t rsp;          // Saved stack pointer
    uint64_t kernel_rsp;   // Kernel stack top for this task
    task_state_t state;
    struct task* next;     // Next in global circular list
    
    // Process hierarchy
    struct task* parent;
    struct task* first_child;
    struct task* next_sibling;
    
    int exit_code;
    
    void* stack_base;      // For freeing later
    uint64_t* pml4;        // Address space
    vfs_file_t* fd_table[VFS_MAX_FILES];

    // Signals
    uint32_t pending_signals;
    uint32_t signal_mask;
    void* signal_handlers[NSIG];

    char cwd[VFS_MAX_PATH];
    struct tty* controlling_tty;
} task_t;

typedef struct {
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
} user_context_t;

typedef struct {
    uint32_t id;
    task_state_t state;
    uint32_t parent_id;
} task_info_t;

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

#include "syscall.h"

/**
 * @brief Clones the current task.
 */
int task_fork(syscall_regs_t* regs);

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
 * @brief Voluntarily terminates the current task.
 */
void task_exit(int code);

/**
 * @brief Waits for a child process to terminate.
 * @param pid The PID to wait for, or -1 for any child.
 * @param status Pointer to store the exit code.
 * @return The PID of the terminated child, or -1 on error.
 */
int task_wait(int pid, int* status);

/**
 * @brief Returns the current running task.
 */
task_t* task_get_current(void);

/**
 * @brief Finds a task by its ID.
 */
task_t* task_get_by_id(uint32_t id);

/**
 * @brief Put current task to sleep on a wait queue.
 */
void task_sleep(wait_queue_t* queue);

/**
 * @brief Wake up all tasks on a wait queue.
 */
void task_wakeup(wait_queue_t* queue);

/**
 * @brief Sets up standard file descriptors (0, 1, 2) for a task.
 */
int task_setup_standard_fds(task_t* task, const char* tty_path);

/**
 * @brief Gets info about all tasks.
 */
int task_get_all_info(task_info_t* buf, int max_count);

#endif

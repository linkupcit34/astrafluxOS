#include "task.h"
#include "mm/heap.h"
#include "mm/vmm.h"
#include "log.h"
#include "lib/string.h"

static task_t* current_task = NULL;
static task_t* task_list = NULL;
static uint32_t next_pid = 0;

void task_init() {
    // Create TCB for the current main task
    current_task = kmalloc(sizeof(task_t));
    memset(current_task, 0, sizeof(task_t));
    current_task->id = next_pid++;
    current_task->state = TASK_RUNNING;
    current_task->stack_base = NULL; // Main stack is already set up
    current_task->pml4 = vmm_get_current_pml4();
    current_task->next = current_task; // Circular list
    task_list = current_task;
    
    log_info("Task: Multitasking initialized. Main task ID: %d", current_task->id);
}

task_t* task_create(void (*entry)()) {
    task_t* new_task = kmalloc(sizeof(task_t));
    memset(new_task, 0, sizeof(task_t));
    new_task->id = next_pid++;
    new_task->state = TASK_READY;
    
    // Allocate stack
    new_task->stack_base = kmalloc(TASK_STACK_SIZE);
    uint64_t* stack_top = (uint64_t*)((uint8_t*)new_task->stack_base + TASK_STACK_SIZE);
    
    // Prepare initial stack frame (interrupt_frame_t)
    // Move stack pointer down to fit interrupt_frame_t
    stack_top -= (sizeof(interrupt_frame_t) / sizeof(uint64_t));
    interrupt_frame_t* frame = (interrupt_frame_t*)stack_top;
    
    memset(frame, 0, sizeof(interrupt_frame_t));
    
    frame->rip = (uint64_t)entry;
    frame->cs = 0x08; // Kernel code segment
    frame->rflags = 0x202; // IF (Interrupt Flag) set
    frame->rsp = (uint64_t)(stack_top + (sizeof(interrupt_frame_t) / sizeof(uint64_t)));
    frame->ss = 0x10; // Kernel data segment
    
    // Initial registers can be zero, but some might need specific values if we used them
    
    new_task->rsp = (uint64_t)stack_top;
    
    // Add to circular list
    new_task->next = task_list->next;
    task_list->next = new_task;
    
    log_info("Task: Created task %d at entry 0x%x", new_task->id, entry);
    return new_task;
}

task_t* task_create_user(uint64_t entry, uint64_t stack_top, uint64_t* pml4) {
    task_t* new_task = kmalloc(sizeof(task_t));
    memset(new_task, 0, sizeof(task_t));
    new_task->id = next_pid++;
    new_task->state = TASK_READY;
    new_task->pml4 = pml4;

    // We need a KERNEL stack for the task to store its context when it's not running
    void* kernel_stack = kmalloc(TASK_STACK_SIZE);
    new_task->stack_base = kernel_stack;
    uint64_t* stack = (uint64_t*)((uint64_t)kernel_stack + TASK_STACK_SIZE);

    // Prepare initial stack frame (interrupt_frame_t)
    stack -= (sizeof(interrupt_frame_t) / sizeof(uint64_t));
    interrupt_frame_t* frame = (interrupt_frame_t*)stack;
    memset(frame, 0, sizeof(interrupt_frame_t));

    frame->ss = 0x1B;          // User Data Segment | RPL 3
    frame->rsp = stack_top;    // User Stack Pointer
    frame->rflags = 0x202;     // RFLAGS (IF=1, bit 1 set)
    frame->cs = 0x23;          // User Code Segment | RPL 3
    frame->rip = entry;        // Entry Point

    new_task->rsp = (uint64_t)stack;

    // Add to task list
    new_task->next = task_list->next;
    task_list->next = new_task;

    log_info("Task: Created user task %d at entry 0x%lx, stack 0x%lx", new_task->id, entry, stack_top);
    return new_task;
}

uint64_t schedule(uint64_t current_rsp) {
    if (!current_task) return current_rsp;
    
    // Save current task's stack pointer
    current_task->rsp = current_rsp;
    
    // Pick next task (Round Robin)
    current_task = current_task->next;
    
    // Skip terminated tasks
    while (current_task->state == TASK_TERMINATED) {
        current_task = current_task->next;
    }
    
    current_task->state = TASK_RUNNING;

    // Switch address space if necessary
    if (current_task->pml4) {
        // Ensure kernel PML4 entry is preserved in the new address space
        uint64_t* current_pml4 = vmm_get_current_pml4();
        if (current_task->pml4 != current_pml4) {
             // In x86_64, the first 512GB are in PML4[0]. Kernel usually lives there in identity map.
             // Copying PML4[0] ensures identity map is preserved.
             current_task->pml4[0] = current_pml4[0];
             vmm_switch_pml4(current_task->pml4);
        }
    }

    return current_task->rsp;
}

void task_yield() {
    // Voluntary yield: trigger timer interrupt (vector 32)
    // In x86_64 we can use 'int $32'
    __asm__ volatile("int $32");
}

task_t* task_get_current(void) {
    return current_task;
}

void task_switch_to_user(void (*entry)()) {
    // Allocate user stack
    void* user_stack = kmalloc(TASK_STACK_SIZE);
    uint64_t stack_top = (uint64_t)user_stack + TASK_STACK_SIZE;

    log_info("Task: Switching to Ring 3 at entry 0x%p, stack 0x%p", entry, stack_top);

    // Prepare stack for iretq to switch to Ring 3
    // Order: SS, RSP, RFLAGS, CS, RIP
    __asm__ volatile(
        "cli\n"
        "mov %0, %%ds\n"
        "mov %0, %%es\n"
        "mov %0, %%fs\n"
        "mov %0, %%gs\n"
        "pushq %0\n"      // SS
        "pushq %1\n"      // RSP
        "pushfq\n"        // RFLAGS
        "popq %%rax\n"
        "orq $0x200, %%rax\n" // Enable interrupts in user mode
        "pushq %%rax\n"
        "pushq %2\n"      // CS
        "pushq %3\n"      // RIP
        "iretq\n"
        : : "r"((uint64_t)0x1B), "r"(stack_top), "r"((uint64_t)0x23), "r"((uint64_t)entry) : "rax", "memory"
    );
}

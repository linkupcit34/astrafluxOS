#include <stdbool.h>
#include "task.h"
#include "mm/heap.h"
#include "mm/vmm.h"
#include "log.h"
#include "signal.h"
#include "lib/string.h"
#include "lib/spinlock.h"
#include "lib/io.h"
#include "drivers/timer.h"

static task_t* current_task = NULL;
static task_t* task_list = NULL;
static uint32_t next_pid = 0;
static spinlock_t task_lock = 0;
tss_t tss;

void tss_set_stack(uint64_t stack) {
    tss.rsp0 = stack;
}

extern uint64_t gdt64;
void tss_init() {
    uint64_t base = (uint64_t)&tss;
    uint32_t limit = sizeof(tss_t) - 1;

    // Получить запись GDT для TSS (запись 5, смещение 40)
    uint8_t* gdt_ptr = (uint8_t*)&gdt64;
    uint8_t* tss_desc = &gdt_ptr[40];

    tss_desc[0] = limit & 0xFF;
    tss_desc[1] = (limit >> 8) & 0xFF;
    tss_desc[2] = base & 0xFF;
    tss_desc[3] = (base >> 8) & 0xFF;
    tss_desc[4] = (base >> 16) & 0xFF;
    tss_desc[5] = 0x89; // Present, DPL 0, Type 9 (TSS)
    tss_desc[6] = ((limit >> 16) & 0x0F);
    tss_desc[7] = (base >> 24) & 0xFF;
    *(uint32_t*)&tss_desc[8] = (base >> 32) & 0xFFFFFFFF;
    *(uint32_t*)&tss_desc[12] = 0;

    memset(&tss, 0, sizeof(tss_t));
    tss.iopb_offset = sizeof(tss_t);

    // Load TSS (Selector 0x28)
    __asm__ volatile("ltr %%ax" : : "a"(0x28));
}

void task_init() {
    // Create TCB for the current main task
    current_task = kmalloc(sizeof(task_t));
    memset(current_task, 0, sizeof(task_t));
    current_task->id = next_pid++;
    current_task->state = TASK_RUNNING;
    current_task->pending_signals = 0;
    current_task->signal_mask = 0;
    memset(current_task->signal_handlers, 0, sizeof(current_task->signal_handlers));
    strcpy(current_task->cwd, "/");
    strcpy(current_task->name, "kernel");
    current_task->controlling_tty = NULL;
    current_task->stack_base = NULL; // Main stack is already set up
    current_task->pml4 = vmm_get_current_pml4();
    current_task->next = current_task; // Circular list
    current_task->msg_wait.head = NULL;
    current_task->msg_wait.tail = NULL;
    task_list = current_task;
    
    tss_init();
    
    log_info("Task: Multitasking initialized. Main task ID: %d", current_task->id);
}

task_t* task_create(void (*entry)()) {
    task_t* new_task = kmalloc(sizeof(task_t));
    if (!new_task) return NULL;
    memset(new_task, 0, sizeof(task_t));
    
    uint64_t rflags = read_rflags();
    cli();
    spin_lock(&task_lock);
    new_task->id = next_pid++;
    spin_unlock(&task_lock);
    write_rflags(rflags);
    
    new_task->state = TASK_READY;
    new_task->pending_signals = 0;
    new_task->signal_mask = 0;
    memset(new_task->signal_handlers, 0, sizeof(new_task->signal_handlers));
    new_task->msg_wait.head = NULL;
    new_task->msg_wait.tail = NULL;
    new_task->msg_count = 0;
    new_task->msg_head = 0;
    new_task->msg_tail = 0;
    new_task->msg_wait.head = NULL;
    new_task->msg_wait.tail = NULL;
    new_task->msg_count = 0;
    new_task->msg_head = 0;
    new_task->msg_tail = 0;
    new_task->controlling_tty = NULL;
    
    // Allocate stack
    new_task->stack_base = kmalloc(TASK_STACK_SIZE);
    if (!new_task->stack_base) {
        kfree(new_task);
        return NULL;
    }
    uint64_t* stack_top = (uint64_t*)((uint8_t*)new_task->stack_base + TASK_STACK_SIZE);
    
    // Prepare initial stack frame (interrupt_frame_t)
    uintptr_t stack_ptr = (uintptr_t)stack_top;
    
    // Add a dummy return address (8 bytes) to satisfy 16-byte alignment 
    // requirements of the function entry point
    stack_ptr -= 8;
    *(uint64_t*)stack_ptr = 0; // Dummy return address

    stack_ptr -= sizeof(interrupt_frame_t);
    // Align to 16 bytes
    stack_ptr &= ~0xF;
    
    interrupt_frame_t* frame = (interrupt_frame_t*)stack_ptr;
    memset(frame, 0, sizeof(interrupt_frame_t));
    
    frame->rip = (uint64_t)entry;
    frame->cs = 0x08; // Kernel code segment
    frame->rflags = 0x202; // IF (Interrupt Flag) set
    frame->rsp = (uint64_t)stack_top - 8; // Align to 16-byte boundary (stack_top-8 + 8 = stack_top, which is 16-byte aligned)
    frame->ss = 0x10; // Kernel data segment
    
    // Initialize general purpose registers to 0
    frame->rax = 0;
    frame->rbx = 0;
    frame->rcx = 0;
    frame->rdx = 0;
    frame->rsi = 0;
    frame->rdi = 0;
    frame->rbp = 0;
    frame->r8 = 0;
    frame->r9 = 0;
    frame->r10 = 0;
    frame->r11 = 0;
    frame->r12 = 0;
    frame->r13 = 0;
    frame->r14 = 0;
    frame->r15 = 0;
    
    new_task->rsp = (uint64_t)stack_ptr;
    new_task->pml4 = vmm_get_current_pml4();
    
    // Process hierarchy
    new_task->parent = current_task;
    if (current_task) {
        new_task->next_sibling = current_task->first_child;
        current_task->first_child = new_task;
    }

    // Add to circular list
    rflags = read_rflags();
    cli();
    spin_lock(&task_lock);
    if (!task_list) {
        task_list = new_task;
        new_task->next = new_task;
    } else {
        new_task->next = task_list->next;
        task_list->next = new_task;
    }
    spin_unlock(&task_lock);
    write_rflags(rflags);
    
    log_info("Task: Created task %d at entry 0x%lx", new_task->id, (uint64_t)entry);
    return new_task;
}

task_t* task_create_user(uint64_t entry, uint64_t stack_top, uint64_t* pml4) {
    task_t* new_task = kmalloc(sizeof(task_t));
    if (!new_task) return NULL;
    memset(new_task, 0, sizeof(task_t));
    
    uint64_t rflags = read_rflags();
    cli();
    spin_lock(&task_lock);
    new_task->id = next_pid++;
    spin_unlock(&task_lock);
    write_rflags(rflags);

    new_task->state = TASK_READY;
    new_task->pml4 = pml4;
    new_task->pending_signals = 0;
    new_task->signal_mask = 0;
    memset(new_task->signal_handlers, 0, sizeof(new_task->signal_handlers));
    new_task->msg_wait.head = NULL;
    new_task->msg_wait.tail = NULL;
    new_task->msg_count = 0;
    new_task->msg_head = 0;
    new_task->msg_tail = 0;

    // We need a KERNEL stack for the task to store its context when it's not running
    void* kernel_stack = kmalloc(TASK_STACK_SIZE);
    if (!kernel_stack) {
        kfree(new_task);
        return NULL;
    }
    new_task->stack_base = kernel_stack;

    // Prepare initial stack frame (interrupt_frame_t)
    uintptr_t kernel_stack_ptr = (uintptr_t)kernel_stack + TASK_STACK_SIZE;

    // Add dummy return address for alignment
    kernel_stack_ptr -= 8;
    *(uint64_t*)kernel_stack_ptr = 0;

    kernel_stack_ptr -= sizeof(interrupt_frame_t);
    kernel_stack_ptr &= ~0xF;

    interrupt_frame_t* frame = (interrupt_frame_t*)kernel_stack_ptr;
    memset(frame, 0, sizeof(interrupt_frame_t));

    frame->ss = 0x1B;          // User Data Segment | RPL 3
    frame->rsp = stack_top - 8;    // User Stack Pointer (aligned)
    frame->rflags = 0x202;     // RFLAGS (IF=1, bit 1 set)
    frame->cs = 0x23;          // User Code Segment | RPL 3
    frame->rip = entry;        // Entry Point

    new_task->rsp = (uint64_t)kernel_stack_ptr;
    new_task->kernel_rsp = (uint64_t)kernel_stack_ptr + sizeof(interrupt_frame_t);

    // Process hierarchy
    new_task->parent = current_task;
    if (current_task) {
        new_task->next_sibling = current_task->first_child;
        current_task->first_child = new_task;
    }

    // Add to task list
    rflags = read_rflags();
    cli();
    spin_lock(&task_lock);
    if (!task_list) {
        task_list = new_task;
        new_task->next = new_task;
    } else {
        new_task->next = task_list->next;
        task_list->next = new_task;
    }
    spin_unlock(&task_lock);
    write_rflags(rflags);

    log_info("Task: Created user task %d at entry 0x%lx, stack 0x%lx", new_task->id, entry, stack_top);
    return new_task;
}

int task_fork(syscall_regs_t* regs) {
    cli();
    spin_lock(&task_lock);

    task_t* parent = current_task;
    task_t* child = kmalloc(sizeof(task_t));
    if (!child) {
        spin_unlock(&task_lock);
        sti();
        return -1;
    }
    memset(child, 0, sizeof(task_t));

    child->id = next_pid++;
    child->state = TASK_READY;
    child->parent = parent;
    child->pending_signals = 0;
    child->signal_mask = parent->signal_mask;
    memcpy(child->signal_handlers, parent->signal_handlers, sizeof(child->signal_handlers));
    strcpy(child->cwd, parent->cwd);
    child->controlling_tty = parent->controlling_tty;
    child->msg_wait.head = NULL;
    child->msg_wait.tail = NULL;
    child->msg_count = 0;
    child->msg_head = 0;
    child->msg_tail = 0;

    // Clone address space using COW
    child->pml4 = vmm_clone_address_space(parent->pml4);
    if (!child->pml4) {
        kfree(child);
        spin_unlock(&task_lock);
        sti();
        return -1;
    }

    // Allocate kernel stack for child
    child->stack_base = kmalloc(TASK_STACK_SIZE);
    if (!child->stack_base) {
        vmm_destroy_address_space(child->pml4);
        kfree(child);
        spin_unlock(&task_lock);
        sti();
        return -1;
    }

    // Set up the child's kernel stack to look like it was interrupted
    // We want it to return to user space with rax=0
    uint64_t child_stack_top = (uint64_t)child->stack_base + TASK_STACK_SIZE;
    uint64_t kernel_stack_ptr = child_stack_top;

    // 1. Prepare interrupt_frame_t at the top of the stack
    kernel_stack_ptr -= sizeof(interrupt_frame_t);
    interrupt_frame_t* frame = (interrupt_frame_t*)kernel_stack_ptr;
    memset(frame, 0, sizeof(interrupt_frame_t));

    // User state from parent's syscall regs
    frame->ss = 0x1B;            // User Data
    frame->rsp = regs->rsp;      // User RSP
    frame->rflags = regs->r11;   // Saved RFLAGS (from syscall)
    frame->cs = 0x23;            // User Code
    frame->rip = regs->rcx;      // Saved RIP (from syscall)
    
    // Return value for child
    frame->rax = 0;
    
    // Copy other registers if needed, but mostly they should be the same as parent's
    frame->rbx = regs->rbx;
    frame->rbp = regs->rbp;
    frame->r12 = regs->r12;
    frame->r13 = regs->r13;
    frame->r14 = regs->r14;
    frame->r15 = regs->r15;
    // Syscall arguments and temporary registers
    frame->rdi = regs->rdi;
    frame->rsi = regs->rsi;
    frame->rdx = regs->rdx;
    frame->r10 = regs->r10;
    frame->r8  = regs->r8;
    frame->r9  = regs->r9;

    child->rsp = kernel_stack_ptr;
    child->kernel_rsp = child_stack_top;

    // Copy file descriptors and increment ref counts
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        child->fd_table[i] = parent->fd_table[i];
        if (child->fd_table[i]) {
            child->fd_table[i]->ref_count++;
        }
    }

    // Add to process hierarchy
    child->next_sibling = parent->first_child;
    parent->first_child = child;

    // Add to circular task list
    child->next = task_list->next;
    task_list->next = child;

    uint32_t child_pid = child->id;

    spin_unlock(&task_lock);
    sti();

    return child_pid;
}

void task_sleep(wait_queue_t* queue) {
    if (!queue) return;
    
    cli();
    spin_lock(&task_lock);
    
    task_t* current = current_task;
    current->state = TASK_BLOCKED;
    
    task_node_t* node = kmalloc(sizeof(task_node_t));
    node->task = current;
    node->next = NULL;
    
    if (!queue->head) {
        queue->head = queue->tail = node;
    } else {
        queue->tail->next = node;
        queue->tail = node;
    }
    
    spin_unlock(&task_lock);
    // cli() всё ещё активен, task_yield сделает sti() при необходимости,
    // или следующая задача получит управление с уже выставленным состоянием
    task_yield();
}

void task_wakeup(wait_queue_t* queue) {
    if (!queue || !queue->head) return;
    
    cli();
    spin_lock(&task_lock);
    
    task_node_t* node = queue->head;
    while (node) {
        node->task->state = TASK_READY;
        task_node_t* next = node->next;
        kfree(node);
        node = next;
    }
    
    queue->head = queue->tail = NULL;
    
    spin_unlock(&task_lock);
    sti();
}

uint64_t schedule(uint64_t current_rsp) {
    if (!current_task) return current_rsp;
    
    // Сохранить указатель стека текущей задачи
    current_task->rsp = current_rsp;
    
    spin_lock(&task_lock);
    // Выбрать следующую задачу (Round Robin)
    task_t* next = current_task->next;
    
    // Пропустить задачи, которые не готовы к выполнению
    // Должна существовать хотя бы одна READY/RUNNING задача (например, idle)
    while (next->state != TASK_READY && next->state != TASK_RUNNING) {
        next = next->next;
        if (next == current_task) break; // Should not happen if idle task exists
    }
    
    current_task = next;
    spin_unlock(&task_lock);
    
    // Обновить TSS новым ядровым стеком задачи
    if (current_task->kernel_rsp) {
        tss_set_stack(current_task->kernel_rsp);
    }
    
    // При необходимости переключить адресное пространство
    if (current_task->pml4) {
        vmm_switch_pml4(current_task->pml4);
    }
    
    return current_task->rsp;
}

static task_t* task_find_by_id(uint32_t id) {
    if (!task_list) return NULL;
    task_t* curr = task_list;
    do {
        if (curr->id == id) return curr;
        curr = curr->next;
    } while (curr != task_list);
    return NULL;
}

static void task_remove_from_list(task_t* task) {
    if (!task_list) return;
    
    task_t* curr = task_list;
    do {
        if (curr->next == task) {
            curr->next = task->next;
            if (task_list == task) {
                task_list = (task == task->next) ? NULL : curr;
            }
            return;
        }
        curr = curr->next;
    } while (curr != task_list);
}

void task_exit(int code) {
    task_t* current = task_get_current();
    log_info("Task: Task %d exiting with code %d", current->id, code);

    // 1. Закрыть все файловые дескрипторы
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (current->fd_table[i]) {
            vfs_close(i);
        }
    }

    // 2. Перепривязать дочерние процессы к init (PID 1) или ядру (PID 0)
    task_t* init_task = task_find_by_id(1);
    if (!init_task) init_task = task_find_by_id(0);

    spin_lock(&task_lock);
    task_t* child = current->first_child;
    while (child) {
        task_t* next_child = child->next_sibling;
        
        child->parent = init_task;
        child->next_sibling = init_task->first_child;
        init_task->first_child = child;
        
        child = next_child;
    }
    current->first_child = NULL;

    // 3. Перевести задачу в состояние ZOMBIE и сохранить код завершения
    current->exit_code = code;
    current->state = TASK_ZOMBIE;

    // 4. Освободить адресное пространство, если это не ядровое
    if (current->pml4 && current->pml4 != vmm_get_kernel_pml4()) {
        uint64_t* pml4_to_free = current->pml4;
        current->pml4 = vmm_get_kernel_pml4();
        vmm_switch_pml4(current->pml4);
        vmm_destroy_address_space(pml4_to_free);
    }

    // 5. Уведомить родителя
    if (current->parent) {
        current->parent->pending_signals |= (1 << SIGCHLD);
        if (current->parent->state == TASK_BLOCKED) {
            current->parent->state = TASK_READY;
        }
    }
    spin_unlock(&task_lock);

    // 6. Бесконечно отдавать управление планировщику
    while(1) {
        task_yield();
    }
}

void task_yield() {
    // Добровольный yield: программно вызвать прерывание таймера (вектор 32)
    __asm__ volatile("int $32");
}

void task_sleep_ticks(uint64_t ticks_to_sleep) {
    uint64_t start = timer_get_ticks();
    uint64_t target = start + ticks_to_sleep;
    while (timer_get_ticks() < target) {
        task_yield();
    }
}

void task_sleep_ms(uint64_t ms) {
    uint32_t freq = timer_get_frequency();
    if (freq == 0) {
        return;
    }
    uint64_t ticks_to_sleep = (ms * freq + 999) / 1000;
    if (ticks_to_sleep == 0) {
        ticks_to_sleep = 1;
    }
    task_sleep_ticks(ticks_to_sleep);
}

task_t* task_get_current() {
    return current_task;
}

int task_setup_standard_fds(task_t* task, const char* tty_path) {
    if (!task) return -1;

    // We need to switch to the task's address space to use VFS safely if needed,
    // but vfs_open uses current_task's fd_table.
    // So we temporarily set current_task to the new task.
    task_t* old_current = current_task;
    current_task = task;

    int fd = vfs_open(tty_path, 0);
    if (fd < 0) {
        current_task = old_current;
        return -1;
    }

    // fd is already 0 if it's the first one.
    // We need to dup it to 1 and 2.
    if (fd != 0) {
        task->fd_table[0] = task->fd_table[fd];
        task->fd_table[0]->ref_count++;
        vfs_close(fd);
    }

    task->fd_table[1] = task->fd_table[0];
    task->fd_table[1]->ref_count++;
    
    task->fd_table[2] = task->fd_table[0];
    task->fd_table[2]->ref_count++;

    current_task = old_current;
    return 0;
}

int task_get_all_info(task_info_t* buf, int max_count) {
    if (!task_list || !buf || max_count <= 0) return 0;

    int count = 0;
    cli();
    spin_lock(&task_lock);
    
    task_t* curr = task_list;
    do {
        buf[count].id = curr->id;
        buf[count].state = curr->state;
        buf[count].parent_id = curr->parent ? curr->parent->id : 0;
        strncpy(buf[count].name, curr->name, 32);
        count++;
        curr = curr->next;
    } while (curr != task_list && count < max_count);

    spin_unlock(&task_lock);
    sti();
    return count;
}

task_t* task_get_by_id(uint32_t id) {
    cli();
    spin_lock(&task_lock);
    task_t* start = task_list;
    if (!start) {
        spin_unlock(&task_lock);
        return NULL;
    }
    task_t* curr = start;
    do {
        if (curr->id == id) {
            spin_unlock(&task_lock);
            return curr;
        }
        curr = curr->next;
    } while (curr != start);
    spin_unlock(&task_lock);
    return NULL;
}

task_t* task_get_by_name(const char* name) {
    cli();
    spin_lock(&task_lock);
    task_t* start = task_list;
    if (!start) {
        spin_unlock(&task_lock);
        return NULL;
    }
    task_t* curr = start;
    do {
        if (strcmp(curr->name, name) == 0) {
            spin_unlock(&task_lock);
            return curr;
        }
        curr = curr->next;
    } while (curr != start);
    spin_unlock(&task_lock);
    return NULL;
}

int task_wait(int pid, int* status) {
    task_t* current = task_get_current();
    
    while (1) {
        task_t* child = NULL;
        task_t* prev_child = NULL;
        bool found_any_child = false;

        spin_lock(&task_lock);
        child = current->first_child;
        while (child) {
            if (pid == -1 || child->id == (uint32_t)pid) {
                found_any_child = true;
                if (child->state == TASK_ZOMBIE) {
                    // Found a zombie child!
                    if (status) *status = child->exit_code;
                    uint32_t child_pid = child->id;

                    // Remove from parent's child list
                    if (prev_child) {
                        prev_child->next_sibling = child->next_sibling;
                    } else {
                        current->first_child = child->next_sibling;
                    }

                    // Remove from global circular list
                    task_remove_from_list(child);
                    spin_unlock(&task_lock);

                    // Free resources
                    if (child->stack_base) kfree(child->stack_base);
                    kfree(child);

                    return child_pid;
                }
            }
            prev_child = child;
            child = child->next_sibling;
        }

        if (!found_any_child) {
            spin_unlock(&task_lock);
            return -1;
        }

        // No zombie found, but children exist. Block and wait.
        current->state = TASK_BLOCKED;
        spin_unlock(&task_lock);
        task_yield();
    }
}

int task_msg_send_kernel(uint32_t dest_pid, ipc_msg_t* msg) {
    task_t* target = task_get_by_id(dest_pid);
    if (!target) return -1;

    // In IRQ, we must use spin_trylock or be very careful.
    // However, task_get_by_id already holds task_lock.
    // Wait, task_get_by_id releases the lock before returning.
    // So we need to re-acquire it or change how it works.
    
    cli();
    spin_lock(&task_lock);
    if (target->msg_count >= MAX_TASK_MESSAGES) {
        spin_unlock(&task_lock);
        sti();
        return -2;
    }

    target->msg_queue[target->msg_tail] = *msg;
    target->msg_tail = (target->msg_tail + 1) % MAX_TASK_MESSAGES;
    target->msg_count++;

    task_wakeup(&target->msg_wait);
    spin_unlock(&task_lock);
    sti();
    return 0;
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

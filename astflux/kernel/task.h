#ifndef TASK_H
#define TASK_H

#include <stdint.h>
#include "arch/x86_64/idt.h"
#include "fs/vfs.h"
#include "signal.h"
#include "ipc.h"

#define TASK_STACK_SIZE 0x4000 // 16 КБ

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
    uint64_t rsp;          // Сохранённый указатель стека
    uint64_t kernel_rsp;   // Верх ядрового стека для этой задачи
    task_state_t state;
    struct task* next;     // Следующая задача в глобальном кольцевом списке
    
    // Иерархия процессов
    struct task* parent;
    struct task* first_child;
    struct task* next_sibling;
    
    int exit_code;
    
    void* stack_base;      // База стека для последующего освобождения
    uint64_t* pml4;        // Адресное пространство
    vfs_file_t* fd_table[VFS_MAX_FILES];

    // Сигналы
    uint32_t pending_signals;
    uint32_t signal_mask;
    void* signal_handlers[NSIG];

    char cwd[VFS_MAX_PATH];
    char name[32];
    struct tty* controlling_tty;

    // Управление памятью
    uint64_t heap_start;
    uint64_t heap_end;

    // Очередь сообщений IPC
    ipc_msg_t msg_queue[MAX_TASK_MESSAGES];
    uint32_t msg_head;
    uint32_t msg_tail;
    uint32_t msg_count;
    wait_queue_t msg_wait;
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
    char name[32];
} task_info_t;

/**
 * Переход в Ring 3 и запуск пользовательского кода.
 */
void task_switch_to_user(void (*entry)());

/**
 * Инициализация подсистемы многозадачности.
 */
void task_init();

/**
 * Создать новую ядровую задачу.
 * entry — точка входа задачи.
 * Возвращает указатель на структуру задачи.
 */
task_t* task_create(void (*entry)());

/**
 * Создать новую пользовательскую задачу (ELF‑процесс).
 */
task_t* task_create_user(uint64_t entry, uint64_t stack_top, uint64_t* pml4);

#include "syscall.h"

/**
 * Клонировать текущую задачу (fork).
 */
int task_fork(syscall_regs_t* regs);

/**
 * Планировщик: выбирает следующую задачу для выполнения.
 * current_rsp — текущий указатель стека (сохраняется).
 * Возвращает указатель стека следующей задачи.
 */
uint64_t schedule(uint64_t current_rsp);

/**
 * Добровольная передача управления планировщику (yield).
 */
void task_yield();

/**
 * Добровольное завершение текущей задачи.
 */
void task_exit(int code);

/**
 * Ожидать завершения дочернего процесса.
 * pid — PID дочернего процесса или -1 для ожидания любого.
 * status — куда сохранить код завершения.
 * Возвращает PID завершившегося процесса или -1 при ошибке.
 */
int task_wait(int pid, int* status);
int task_msg_send_kernel(uint32_t dest_pid, ipc_msg_t* msg);

/**
 * Получить указатель на текущую выполняющуюся задачу.
 */
task_t* task_get_current(void);

/**
 * Найти задачу по её PID.
 */
task_t* task_get_by_id(uint32_t id);

/**
 * Найти задачу по имени.
 */
task_t* task_get_by_name(const char* name);

/**
 * Усыпить текущую задачу на очереди ожидания.
 */
void task_sleep(wait_queue_t* queue);

/**
 * Разбудить все задачи на очереди ожидания.
 */
void task_wakeup(wait_queue_t* queue);

/**
 * Настроить стандартные файловые дескрипторы (0, 1, 2) для задачи.
 */
int task_setup_standard_fds(task_t* task, const char* tty_path);

/**
 * Получить информацию обо всех задачах.
 */
int task_get_all_info(task_info_t* buf, int max_count);

void task_sleep_ticks(uint64_t ticks);

void task_sleep_ms(uint64_t ms);

#endif

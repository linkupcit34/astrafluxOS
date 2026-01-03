#include "syscall.h"
#include "fs/vfs.h"
#include "fs/pipe.h"
#include "task.h"
#include "elf.h"
#include "log.h"
#include "lib/string.h"
#include "signal.h"
#include "tty.h"
#include "drivers/video/vga.h"
#include "drivers/video/fb.h"
#include "mm/shm.h"
#include "mm/pmm.h"
#include "ipc.h"

#define MSR_EFER    0xC0000080
#define MSR_STAR    0xC0000081
#define MSR_LSTAR   0xC0000082
#define MSR_SFMASK  0xC0000084

extern void syscall_entry(void);

static inline void wrmsr(uint32_t msr, uint64_t val) {
    uint32_t low = (uint32_t)val;
    uint32_t high = (uint32_t)(val >> 32);
    __asm__ volatile("wrmsr" : : "c"(msr), "a"(low), "d"(high));
}

static inline uint64_t rdmsr(uint32_t msr) {
    uint32_t low, high;
    __asm__ volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | low;
}

void syscall_init(void) {
    // Enable SYSCALL/SYSRET in EFER (bit 0)
    uint64_t efer = rdmsr(MSR_EFER);
    wrmsr(MSR_EFER, efer | 1);

    uint64_t star = ((uint64_t)0x10 << 48) | ((uint64_t)0x08 << 32);
    wrmsr(MSR_STAR, star);

    // LSTAR: Target RIP for syscall
    wrmsr(MSR_LSTAR, (uint64_t)syscall_entry);

    // SFMASK: RFLAGS mask (interrupts disabled during syscall entry)
    wrmsr(MSR_SFMASK, 0x200);

    log_info("Syscall: MSR registers configured");
}

uint64_t exec_new_rip = 0;
uint64_t exec_new_rsp = 0;

uint64_t syscall_handler(syscall_regs_t* regs) {
    uint64_t syscall_num = regs->rax;
    task_t* current = task_get_current();
    uint64_t ret = 0;
    
    switch (syscall_num) {
        case 1: { // write(fd, buf, size)
            int fd = (int)regs->rdi;
            uint8_t* buf = (uint8_t*)regs->rsi;
            size_t size = (size_t)regs->rdx;
            ret = vfs_write(fd, buf, size);
            break;
        }
        case 2: // yield
            task_yield();
            break;
        case 3: // exit(code)
            task_exit((int)regs->rdi);
            break;
        case 4: { // open(path, flags)
            const char* path = (const char*)regs->rdi;
            uint32_t flags = (uint32_t)regs->rsi;
            ret = vfs_open(path, flags);
            break;
        }
        case 5: { // read(fd, buf, size)
            int fd = (int)regs->rdi;
            uint8_t* buf = (uint8_t*)regs->rsi;
            size_t size = (size_t)regs->rdx;
            ret = vfs_read(fd, buf, size);
            break;
        }
        case 6: { // exec(path, argv)
            const char* path = (const char*)regs->rdi;
            char* const* argv = (char* const*)regs->rsi;
            ret = elf_exec(path, argv);
            if (ret == 0xDEADBEEF) {
                regs->rcx = exec_new_rip;
                regs->rsp = exec_new_rsp;
            }
            break;
        }
        case 7: { // close(fd)
            int fd = (int)regs->rdi;
            ret = vfs_close(fd);
            break;
        }
        case 8: { // create(path)
            const char* path = (const char*)regs->rdi;
            ret = vfs_create(path);
            break;
        }
        case 9: { // mkdir(path)
            const char* path = (const char*)regs->rdi;
            ret = vfs_mkdir(path);
            break;
        }
        case 10: { // stat(path, buf)
            const char* path = (const char*)regs->rdi;
            vfs_stat_t* buf = (vfs_stat_t*)regs->rsi;
            ret = vfs_stat(path, buf);
            break;
        }
        case 11: { // readdir(fd, index, buf)
            int fd = (int)regs->rdi;
            uint32_t index = (uint32_t)regs->rsi;
            vfs_dirent_t* buf = (vfs_dirent_t*)regs->rdx;
            ret = vfs_readdir(fd, index, buf);
            break;
        }
        case 12: { // wait(pid, status)
            int pid = (int)regs->rdi;
            int* status = (int*)regs->rsi;
            ret = task_wait(pid, status);
            break;
        }
        case 13: { // pipe(fds)
            int* fds = (int*)regs->rdi;
            ret = sys_pipe(fds);
            break;
        }
        case 14: { // kill(pid, sig)
            uint32_t pid = (uint32_t)regs->rdi;
            int sig = (int)regs->rsi;
            ret = signal_send(pid, sig);
            break;
        }
        case 15: { // signal(sig, handler)
            int sig = (int)regs->rdi;
            void* handler = (void*)regs->rsi;
            if (sig < 0 || sig >= NSIG) {
                ret = -1;
            } else {
                current->signal_handlers[sig] = handler;
                ret = 0;
            }
            break;
        }
        case 16: // fork()
            ret = task_fork(regs);
            break;
        case 17: { // get_tasks(buf, count)
            task_info_t* buf = (task_info_t*)regs->rdi;
            int count = (int)regs->rsi;
            ret = task_get_all_info(buf, count);
            break;
        }
        case 18: { // clear_screen()
            vga_clear();
            ret = 0;
            break;
        }
        case 19: { // chdir(path)
            const char* path = (const char*)regs->rdi;
            ret = vfs_chdir(path);
            break;
        }
        case 20: { // dup2(oldfd, newfd)
            int oldfd = (int)regs->rdi;
            int newfd = (int)regs->rsi;
            ret = vfs_dup2(oldfd, newfd);
            break;
        }
        case 21: { // fb_get_info(info)
            fb_info_t* info = (fb_info_t*)regs->rdi;
            ret = sys_fb_get_info(info);
            break;
        }
        case 22: { // shmget(key, size, flags)
            int key = (int)regs->rdi;
            size_t size = (size_t)regs->rsi;
            int flags = (int)regs->rdx;
            ret = sys_shmget(key, size, flags);
            break;
        }
        case 23: { // shmat(shmid, addr, flags)
            int shmid = (int)regs->rdi;
            void* addr = (void*)regs->rsi;
            int flags = (int)regs->rdx;
            ret = (uint64_t)sys_shmat(shmid, addr, flags);
            break;
        }
        case 24: { // shmdt(addr)
            void* addr = (void*)regs->rdi;
            ret = sys_shmdt(addr);
            break;
        }
        case 25: { // shmctl(shmid, cmd, buf)
            int shmid = (int)regs->rdi;
            int cmd = (int)regs->rsi;
            void* buf = (void*)regs->rdx;
            ret = sys_shmctl(shmid, cmd, buf);
            break;
        }
        case 26: { // msg_send(dest_pid, msg)
            uint32_t dest_pid = (uint32_t)regs->rdi;
            ipc_msg_t* msg = (ipc_msg_t*)regs->rsi;
            task_t* target = task_get_by_id(dest_pid);
            if (!target) {
                ret = -1;
            } else if (target->msg_count >= MAX_TASK_MESSAGES) {
                ret = -2;
            } else {
                target->msg_queue[target->msg_tail] = *msg;
                target->msg_queue[target->msg_tail].sender_id = current->id;
                target->msg_tail = (target->msg_tail + 1) % MAX_TASK_MESSAGES;
                target->msg_count++;
                task_wakeup(&target->msg_wait);
                ret = 0;
            }
            break;
        }
        case 27: { // получить сообщение IPC (msg_recv)
            ipc_msg_t* msg = (ipc_msg_t*)regs->rdi;
            int block = (int)regs->rsi;
            while (current->msg_count == 0) {
                if (!block) {
                    ret = -1;
                    goto out_signals;
                }
                task_sleep(&current->msg_wait);
            }
            *msg = current->msg_queue[current->msg_head];
            current->msg_head = (current->msg_head + 1) % MAX_TASK_MESSAGES;
            current->msg_count--;
            ret = 0;
            break;
        }
        case 28: { // получить PID по имени процесса
            const char* name = (const char*)regs->rdi;
            task_t* task = task_get_by_name(name);
            ret = task ? task->id : (uint64_t)-1;
            break;
        }
        case 29: { // получить текущий каталог (getcwd)
            char* buf = (char*)regs->rdi;
            size_t size = (size_t)regs->rsi;
            if (!buf) {
                ret = (uint64_t)-1;
            } else {
                strncpy(buf, current->cwd, size);
                ret = 0;
            }
            break;
        }
        case 30: { // изменить границу кучи процесса (brk)
            ret = sys_brk(regs->rdi);
            break;
        }
        case 31: { // установить процесс в качестве foreground для TTY
            uint32_t pid = (uint32_t)regs->rdi;
            task_t* target = task_get_by_id(pid);
            if (target && current->controlling_tty) {
                current->controlling_tty->foreground_task = target;
                ret = 0;
            } else {
                ret = -1;
            }
            break;
        }
        case 32: { // ioctl над файловым дескриптором
            int fd = (int)regs->rdi;
            uint32_t cmd = (uint32_t)regs->rsi;
            void* arg = (void*)regs->rdx;
            ret = vfs_ioctl(fd, cmd, arg);
            break;
        }
        case 33: { // получить PID текущего процесса
            ret = current->id;
            break;
        }
        case 34: { // получить PID родительского процесса
            ret = current->parent ? current->parent->id : 0;
            break;
        }
        case 35: { // получить информацию о памяти (mem_info)
            typedef struct {
                uint64_t total;
                uint64_t used;
                uint64_t free;
            } user_mem_info_t;
            user_mem_info_t* info = (user_mem_info_t*)regs->rdi;
            info->total = pmm_get_total_memory();
            info->used = pmm_get_used_memory();
            info->free = pmm_get_free_memory();
            ret = 0;
            break;
        }
        case 36: { // усыпить процесс на заданное число миллисекунд
            uint64_t ms = regs->rdi;
            extern void task_sleep_ms(uint64_t ms);
            task_sleep_ms(ms);
            ret = 0;
            break;
        }
        default:
            log_error("Syscall: Unknown syscall %d", syscall_num);
            ret = -1;
            break;
    }

out_signals:
    signal_handle_pending();
    return ret;
}

#include "syscall.h"
#include "fs/vfs.h"
#include "fs/pipe.h"
#include "task.h"
#include "elf.h"
#include "log.h"
#include "signal.h"
#include "drivers/keyboard.h"
#include "drivers/video/vga.h"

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

    // STAR: CS/SS for syscall and sysret
    // [63:48] User CS/SS base: User Code = (base + 16), User Data = (base + 8)
    // [47:32] Kernel CS/SS base: Kernel Code = base, Kernel Data = (base + 8)
    // Our GDT: 0x08 Kernel Code, 0x10 Kernel Data, 0x18 User Data, 0x20 User Code
    // For SYSRET to work with our GDT, base must be 0x10.
    // Kernel Code = 0x08, Kernel Data = 0x10.
    // User Code = 0x10 + 16 = 0x20, User Data = 0x10 + 8 = 0x18.
    uint64_t star = ((uint64_t)0x10 << 48) | ((uint64_t)0x08 << 32);
    wrmsr(MSR_STAR, star);

    // LSTAR: Target RIP for syscall
    wrmsr(MSR_LSTAR, (uint64_t)syscall_entry);

    // SFMASK: RFLAGS mask (interrupts disabled during syscall entry)
    // 0x200 is IF (Interrupt Flag)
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
        default:
            log_error("Syscall: Unknown syscall %d", syscall_num);
            break;
    }

out:
    // Handle signals before returning to user space
    signal_handle_pending();
    
    return ret;
}

#include "syscall.h"
#include "fs/vfs.h"
#include "task.h"
#include "elf.h"
#include "log.h"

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

typedef struct {
    uint64_t r11; // Saved rflags
    uint64_t rcx; // Saved rip
    uint64_t r10; // Arg 4
    uint64_t r8;  // Arg 5
    uint64_t r9;  // Arg 6
    uint64_t rdx; // Arg 3
    uint64_t rsi; // Arg 2
    uint64_t rdi; // Arg 1
    uint64_t rax; // Syscall number
} syscall_regs_t;

uint64_t syscall_handler(syscall_regs_t* regs) {
    uint64_t syscall_num = regs->rax;
    task_t* current = task_get_current();
    
    switch (syscall_num) {
        case 1: { // write(fd, buf, size)
            int fd = (int)regs->rdi;
            uint8_t* buf = (uint8_t*)regs->rsi;
            size_t size = (size_t)regs->rdx;

            if (fd == 1 || fd == 2) { // stdout/stderr
                log_info("[USER] %s", (char*)buf);
                return size;
            }

            if (fd >= 0 && fd < VFS_MAX_FILES && current->fd_table[fd]) {
                return vfs_write(current->fd_table[fd], 0, size, buf); // offset 0 for now
            }
            return -1;
        }
        case 2: // yield
            task_yield();
            break;
        case 3: // exit
            log_info("Task %d exited", current->id);
            current->state = TASK_TERMINATED;
            task_yield();
            break;
        case 4: { // open(path, flags)
            const char* path = (const char*)regs->rdi;
            vfs_node_t* node = vfs_open(path, regs->rsi);
            if (!node) return -1;

            for (int i = 3; i < VFS_MAX_FILES; i++) { // 0,1,2 reserved
                if (!current->fd_table[i]) {
                    current->fd_table[i] = node;
                    return i;
                }
            }
            return -1;
        }
        case 5: { // read(fd, buf, size)
            int fd = (int)regs->rdi;
            uint8_t* buf = (uint8_t*)regs->rsi;
            size_t size = (size_t)regs->rdx;

            if (fd >= 0 && fd < VFS_MAX_FILES && current->fd_table[fd]) {
                return vfs_read(current->fd_table[fd], 0, size, buf);
            }
            return -1;
        }
        case 6: { // exec(path)
            const char* path = (const char*)regs->rdi;
            return elf_load(path);
        }
        default:
            log_warn("Syscall: Unknown syscall %d", syscall_num);
            break;
    }
    
    return 0;
}

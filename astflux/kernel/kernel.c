#include <stdint.h>
#include "arch/x86_64/idt.h"
#include "multiboot2.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "mm/heap.h"
#include "task.h"
#include "syscall.h"
#include "elf.h"
#include "fs/vfs.h"
#include "tty.h"
#include "console.h"
#include "pty.h"
#include "drivers/timer.h"
#include "drivers/keyboard.h"
#include "drivers/serial.h"
#include "lib/string.h"
#include "lib/io.h"
#include "log.h"

/* Multiboot 1 structures */
typedef struct {
    uint32_t flags;
    uint32_t mem_lower;
    uint32_t mem_upper;
    uint32_t boot_device;
    uint32_t cmdline;
    uint32_t mods_count;
    uint32_t mods_addr;
    uint32_t syms[4];
    uint32_t mmap_length;
    uint32_t mmap_addr;
    uint32_t drives_length;
    uint32_t drives_addr;
    uint32_t config_table;
    uint32_t boot_loader_name;
    uint32_t apm_table;
    uint32_t vbe_control_info;
    uint32_t vbe_mode_info;
    uint16_t vbe_mode;
    uint16_t vbe_interface_seg;
    uint16_t vbe_interface_off;
    uint16_t vbe_interface_len;
} multiboot_info_t;

typedef struct {
    uint32_t size;
    uint64_t addr;
    uint64_t len;
    uint32_t type;
} __attribute__((packed)) multiboot_mmap_entry_t;

/* Missing Multiboot2 defines */
#define MULTIBOOT2_TAG_TYPE_BASIC_MEMINFO 4
#define MULTIBOOT2_MEMORY_AVAILABLE 1

struct multiboot2_tag_basic_meminfo {
    uint32_t type;
    uint32_t size;
    uint32_t mem_lower;
    uint32_t mem_upper;
};

extern void load_gdt(void* gdt_ptr);
extern void idt_load(struct idt_ptr* idt_ptr);
extern uint64_t gdt64;
extern uint64_t gdt64_end;
extern void* idt;
extern uint64_t kernel_start;
extern uint64_t kernel_end;

typedef struct {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) gdt_ptr_t;

static gdt_ptr_t gdt_ptr;

void test_task_a() {
    while(1) {
        log_info("Task A: working...");
        for(volatile uint64_t i = 0; i < 20000000; i++);
    }
}

void test_task_b() {
    while(1) {
        log_info("Task B: working...");
        for(volatile uint64_t i = 0; i < 20000000; i++);
    }
}

void test_vfs() {
    log_info("VFS Test: Starting...");

    // 1. List root directory
    int fd = vfs_open("/", 0);
    if (fd < 0) {
        log_error("VFS Test: Failed to open root directory");
        return;
    }

    log_info("VFS Test: Root directory entries:");
    vfs_dirent_t de;
    int i = 0;
    while (vfs_readdir(fd, i++, &de) == 0) {
        log_info("  - %s (inode: %d, type: %s)", 
            de.name, de.inode_num, 
            de.type == VFS_DIRECTORY ? "DIR" : "FILE");
    }
    vfs_close(fd);

    // 2. Create a directory
    if (vfs_mkdir("/test_dir") == 0) {
        log_info("VFS Test: Created /test_dir");
    } else {
        log_error("VFS Test: Failed to create /test_dir");
    }

    // 3. Create a file in the new directory
    if (vfs_create("/test_dir/hello.txt") == 0) {
        log_info("VFS Test: Created /test_dir/hello.txt");
    } else {
        log_error("VFS Test: Failed to create /test_dir/hello.txt");
    }

    // 4. Write to the file
    int file_fd = vfs_open("/test_dir/hello.txt", 0);
    if (file_fd >= 0) {
        const char* msg = "Hello VFS World!";
        vfs_write(file_fd, msg, strlen(msg));
        log_info("VFS Test: Written to /test_dir/hello.txt");
        vfs_close(file_fd);
    } else {
        log_error("VFS Test: Failed to open /test_dir/hello.txt for writing");
    }

    // 5. Read from the file
    file_fd = vfs_open("/test_dir/hello.txt", 0);
    if (file_fd >= 0) {
        char buf[64];
        memset(buf, 0, sizeof(buf));
        size_t bytes = vfs_read(file_fd, buf, sizeof(buf) - 1);
        log_info("VFS Test: Read from /test_dir/hello.txt: '%s' (%d bytes)", buf, bytes);
        vfs_close(file_fd);
    } else {
        log_error("VFS Test: Failed to open /test_dir/hello.txt for reading");
    }

    // 6. Stat the file
    vfs_stat_t st;
    if (vfs_stat("/test_dir/hello.txt", &st) == 0) {
        log_info("VFS Test: Stat /test_dir/hello.txt: size=%d, inode=%d, type=%d", 
            st.size, st.inode_num, st.type);
    }

    log_info("VFS Test: Completed successfully");
}

void test_task_function() {
    log_info("Test Task: Started, PID %d", task_get_current()->id);
    for(int i = 0; i < 3; i++) {
        log_info("Test Task: Iteration %d", i);
        task_yield();
    }
    log_info("Test Task: Exiting with code 42");
    task_exit(42);
}

#include "fs/pipe.h"
#include "log.h"

void test_pipe() {
    int fds[2];
    if (sys_pipe(fds) < 0) {
        log_error("Pipe Test: Failed to create pipe");
        return;
    }

    log_info("Pipe Test: Created pipe, FDs: %d, %d", fds[0], fds[1]);

    char* msg = "Hello from Pipe!";
    vfs_write(fds[1], msg, strlen(msg) + 1);
    log_info("Pipe Test: Written to pipe");

    char buf[32];
    vfs_read(fds[0], buf, 32);
    log_info("Pipe Test: Read from pipe: %s", buf);

    vfs_close(fds[0]);
    vfs_close(fds[1]);
    log_info("Pipe Test: Completed successfully");
}

void kernel_main(uint64_t magic, uint64_t addr) {
    /* Initialize Serial for early debugging */
    serial_init();
    serial_puts("Kernel starting...\n");

    /* Initialize GDT first to have a stable environment */
    gdt_ptr.limit = (uint16_t)((uint64_t)&gdt64_end - (uint64_t)&gdt64 - 1);
    gdt_ptr.base = (uint64_t)&gdt64;
    load_gdt(&gdt_ptr);

    /* Initialize IDT early to catch exceptions */
    idt_init();

    /* Initialize Logger and VGA */
    log_init();
    
    log_info("AstraFlux OS: kernel loaded");

    uint64_t mem_upper = 0;
    void* mmap_addr = NULL;
    uint32_t mmap_length = 0;

    if (magic == 0x2BADB002) {
        log_info("Multiboot 1 detected, magic: 0x%lx, addr: 0x%lx", magic, addr);
        multiboot_info_t* mbi = (multiboot_info_t*)addr;
        log_info("MBI Flags: 0x%x", mbi->flags);
        mem_upper = mbi->mem_upper;
        mmap_addr = (void*)(uint64_t)mbi->mmap_addr;
        mmap_length = mbi->mmap_length;
        log_info("Mmap Addr: 0x%lx, Mmap Length: %d", (uint64_t)mmap_addr, mmap_length);
    } else if (magic == 0x36d76289) {
        log_info("Multiboot 2 detected, magic: 0x%lx, addr: 0x%lx", magic, addr);
        struct multiboot2_tag* tag;
        for (tag = (struct multiboot2_tag*)(addr + 8);
             tag->type != MULTIBOOT2_TAG_TYPE_END;
             tag = (struct multiboot2_tag*)((uint8_t*)tag + ((tag->size + 7) & ~7))) {
            
            if (tag->type == MULTIBOOT2_TAG_TYPE_BASIC_MEMINFO) {
                mem_upper = ((struct multiboot2_tag_basic_meminfo*)tag)->mem_upper;
            } else if (tag->type == MULTIBOOT2_TAG_TYPE_MMAP) {
                struct multiboot2_tag_mmap* mmap_tag = (struct multiboot2_tag_mmap*)tag;
                mmap_addr = mmap_tag->entries;
                mmap_length = mmap_tag->size - sizeof(struct multiboot2_tag_mmap);
            }
        }
    } else {
        log_error("Unknown boot protocol magic: 0x%lx", magic);
        // Fallback or halt
    }

    /* Initialize Physical Memory Manager */
    uint64_t mem_size = (mem_upper + 1024) * 1024;
    if (mem_upper == 0) mem_size = 128 * 1024 * 1024; // Fallback to 128MB if info missing
    
    void* bitmap_addr = (void*)(((uint64_t)&kernel_end + 4095) & ~4095);
    pmm_init(mem_size, bitmap_addr);
    
    pmm_mark_used((uint64_t)&gdt64);
    // idt is static in idt.c, we'll mark it later or it's in BSS anyway

    if (mmap_addr && mmap_length > 0) {
        if (magic == 0x2BADB002) {
            multiboot_mmap_entry_t* entry = (multiboot_mmap_entry_t*)mmap_addr;
            while ((uint64_t)entry < (uint64_t)mmap_addr + mmap_length) {
                if (entry->type == 1) { // Available
                    log_info("Available region: 0x%lx - 0x%lx", entry->addr, entry->addr + entry->len);
                    for (uint64_t a = entry->addr; a < entry->addr + entry->len; a += 4096) {
                        pmm_mark_free(a);
                    }
                }
                entry = (multiboot_mmap_entry_t*)((uint64_t)entry + entry->size + 4);
            }
        } else {
            struct multiboot2_tag_mmap* mmap_tag = (struct multiboot2_tag_mmap*)((uint8_t*)mmap_addr - sizeof(struct multiboot2_tag_mmap));
            struct multiboot2_mmap_entry* entry;
            for (entry = mmap_tag->entries;
                 (uint8_t*)entry < (uint8_t*)mmap_tag + mmap_tag->size;
                 entry = (struct multiboot2_mmap_entry*)((uint8_t*)entry + mmap_tag->entry_size)) {
                if (entry->type == MULTIBOOT2_MEMORY_AVAILABLE) {
                    for (uint64_t a = entry->addr; a < entry->addr + entry->len; a += 4096) {
                        pmm_mark_free(a);
                    }
                }
            }
        }
    }

    // Reserve kernel memory
    for (uint64_t a = 0; a < (uint64_t)&kernel_end; a += 4096) {
        pmm_mark_used(a);
    }
    // Reserve bitmap and ref_counts memory
    uint64_t bitmap_size = (mem_size / 4096 + 7) / 8;
    uint64_t ref_counts_size = (mem_size / 4096) * sizeof(uint16_t);
    uint64_t total_pmm_meta_size = bitmap_size + ref_counts_size;
    for (uint64_t a = (uint64_t)bitmap_addr; a < (uint64_t)bitmap_addr + total_pmm_meta_size; a += 4096) {
        pmm_mark_used(a);
    }

    vmm_init();
    heap_init();

    /* Initialize VFS - now it can use kmalloc safely */
    vfs_init();

    /* Initialize TTY/Console */
    console_init();
    pty_init_system(); // Create multiple PTY pairs

    log_info("Memory and Core systems initialized");
    log_info("Kernel start: 0x%lx, end: 0x%lx", (uint64_t)&kernel_start, (uint64_t)&kernel_end);
    log_info("GDT base: 0x%lx, IDT base: 0x%lx", (uint64_t)&gdt64, (uint64_t)&idt);

    /* Initialize Multitasking */
    task_init();

    /* Initialize Syscalls */
    syscall_init();

    /* Test VFS */
    test_vfs();

    /* Test Pipe */
    test_pipe();

    /* Initialize Drivers */
    timer_init(100);
    keyboard_init();

    log_info("AstraFlux OS: Kernel initialized successfully");
    
    /* Create some test tasks */
    // task_create(test_task_a);
    // task_create(test_task_b);
    
    /* Enable Interrupts */
    log_info("Kernel: Enabling interrupts...");
    sti();

    /* Load init process */
    log_info("Kernel: Loading processes on VTs...");
    
    task_t* init_task = elf_load_task("/bin/init");
    if (init_task) {
        task_setup_standard_fds(init_task, "/dev/tty0");
    } else {
        log_error("Kernel: Failed to load /bin/init");
    }

    // Start a second shell on tty1
    task_t* shell2 = elf_load_task("/bin/shell");
    if (shell2) {
        task_setup_standard_fds(shell2, "/dev/tty1");
    }
    
    // Start a third shell on tty2
    task_t* shell3 = elf_load_task("/bin/shell");
    if (shell3) {
        task_setup_standard_fds(shell3, "/dev/tty2");
    }

    // Process Lifecycle Test
    log_info("Kernel: Starting Lifecycle Test...");
    task_create(test_task_function);
    
    int status = 0;
    int reaped_pid = task_wait(-1, &status);
    log_info("Kernel: Reaped PID %d with status %d", reaped_pid, status);
    log_info("Kernel: Lifecycle Test Completed.");

    /* Main loop */
    log_info("Kernel: Initialization complete. Entering idle loop.");
    while (1) {
        task_yield();
    }
}

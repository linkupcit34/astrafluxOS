#include <stdint.h>
#include "arch/x86_64/idt.h"
#include "multiboot2.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "mm/heap.h"
#include "mm/shm.h"
#include "task.h"
#include "syscall.h"
#include "elf.h"
#include "fs/vfs.h"
#include "console.h"
#include "pty.h"
#include "drivers/timer.h"
#include "drivers/keyboard.h"
#include "drivers/mouse.h"
#include "drivers/serial.h"
#include "drivers/video/fb.h"
#include "lib/stdio.h"
#include "lib/string.h"
#include "lib/io.h"
#include "log.h"

/* Multiboot 1 structures */
typedef struct {
    uint32_t mod_start;
    uint32_t mod_end;
    uint32_t string;
    uint32_t reserved;
} __attribute__((packed)) multiboot_module_t;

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
    
    /* Framebuffer info (Multiboot 1) */
    uint64_t framebuffer_addr;
    uint32_t framebuffer_pitch;
    uint32_t framebuffer_width;
    uint32_t framebuffer_height;
    uint8_t framebuffer_bpp;
    uint8_t framebuffer_type;
} __attribute__((packed)) multiboot_info_t;

typedef struct {
    uint32_t size;
    uint64_t addr;
    uint64_t len;
    uint32_t type;
} __attribute__((packed)) multiboot_mmap_entry_t;

/* Missing Multiboot2 defines */
#define MULTIBOOT2_TAG_TYPE_BASIC_MEMINFO 4
#define MULTIBOOT2_TAG_TYPE_MODULE 3
#define MULTIBOOT2_MEMORY_AVAILABLE 1
#define MULTIBOOT2_TAG_TYPE_MMAP 6
#define MULTIBOOT2_TAG_TYPE_FRAMEBUFFER 8
#define MULTIBOOT2_TAG_TYPE_CMDLINE 1

#define GUI_ENV_ERROR_CODE 0xE001
#define GUI_EXPECTED_FB_WIDTH 1024
#define GUI_EXPECTED_FB_HEIGHT 768
#define GUI_EXPECTED_FB_BPP 32
#define GUI_EXPECTED_COMPOSER_SIZE 44786
#define GUI_EXPECTED_EXPLORER_SIZE 34791

static char boot_cmdline[128];
static int boot_cmdline_set = 0;

static int str_contains(const char* s, const char* sub) {
    if (!s || !sub) return 0;
    if (!*sub) return 0;
    size_t n = strlen(s);
    size_t m = strlen(sub);
    if (m > n) return 0;
    for (size_t i = 0; i <= n - m; i++) {
        size_t j = 0;
        while (j < m && s[i + j] == sub[j]) j++;
        if (j == m) return 1;
    }
    return 0;
}

static int gui_safe_mode_requested(void) {
    if (!boot_cmdline_set) return 0;
    if (str_contains(boot_cmdline, "gui_safe")) return 1;
    if (str_contains(boot_cmdline, "safemode")) return 1;
    return 0;
}

static int gui_env_verify(void) {
    extern int fb_available;
    if (!fb_available) {
        log_error("ENV GUARD: framebuffer not available");
        return 0;
    }
    fb_info_t* fb = fb_get_info();
    if (!fb) {
        log_error("ENV GUARD: fb_get_info returned NULL");
        return 0;
    }
    if (fb->width != GUI_EXPECTED_FB_WIDTH ||
        fb->height != GUI_EXPECTED_FB_HEIGHT ||
        fb->bpp != GUI_EXPECTED_FB_BPP) {
        log_error("ENV GUARD: framebuffer mismatch, got %ux%u %u, expected %ux%u %u",
                  fb->width, fb->height, fb->bpp,
                  GUI_EXPECTED_FB_WIDTH, GUI_EXPECTED_FB_HEIGHT, GUI_EXPECTED_FB_BPP);
        return 0;
    }
    vfs_stat_t st;
    if (vfs_stat("/bin/composer.elf", &st) != 0) {
        log_error("ENV GUARD: /bin/composer.elf not found");
        return 0;
    }
    if (st.size != GUI_EXPECTED_COMPOSER_SIZE) {
        log_error("ENV GUARD: composer size mismatch, got %d, expected %d", st.size, GUI_EXPECTED_COMPOSER_SIZE);
        return 0;
    }
    if (vfs_stat("/bin/explorer.elf", &st) != 0) {
        log_error("ENV GUARD: /bin/explorer.elf not found");
        return 0;
    }
    if (st.size != GUI_EXPECTED_EXPLORER_SIZE) {
        log_error("ENV GUARD: explorer size mismatch, got %d, expected %d", st.size, GUI_EXPECTED_EXPLORER_SIZE);
        return 0;
    }
    log_info("ENV GUARD: GUI environment verified");
    return 1;
}

struct multiboot2_tag_framebuffer {
    uint32_t type;
    uint32_t size;
    uint64_t common_addr;
    uint32_t common_pitch;
    uint32_t common_width;
    uint32_t common_height;
    uint8_t common_bpp;
    uint8_t common_type;
    uint16_t reserved;
};

struct multiboot2_tag_string {
    uint32_t type;
    uint32_t size;
    char string[0];
};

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
        uint64_t t = timer_get_ticks();
        log_info("Test Task: Iteration %d at tick %lu", i, t);
        task_sleep_ms(1000);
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

void load_module(int i, char* cmdline, void* start, size_t size) {
    if (!cmdline || (uint64_t)cmdline == 0 || (uint64_t)cmdline == 0xFFFFFFFF) {
        cmdline = "unknown";
    }

    log_info("Module %d: %p, size: %u, cmdline: %s", i, start, (unsigned)size, cmdline);
    
    // Get basename of cmdline
    char* name = cmdline;
    if (strcmp(cmdline, "unknown") != 0) {
        // Skip leading spaces
        while (*name == ' ') name++;
        
        char* last_slash = strrchr(name, '/');
        if (last_slash) name = last_slash + 1;
        
        // Truncate at first space if any (to separate path from args)
        char* first_space = strchr(name, ' ');
        if (first_space) {
            // We need to be careful not to modify the original string if it's in the multiboot tag
            // But load_module is called with mod->cmdline which is writable in our identity map
            *first_space = '\0';
        }
    }
    
    if (name[0] == '\0') {
        static char fallback_name[16];
        snprintf(fallback_name, 16, "mod%d", i);
        name = fallback_name;
    }

    log_info("Module %d name: %s", i, name);
    
    // Add to RAMFS /bin/
    char path[128];
    snprintf(path, 128, "/bin/%s", name);
    
    if (vfs_create(path) < 0) {
        log_error("Kernel: Failed to create %s", path);
    }
    int fd = vfs_open(path, 0);
    if (fd >= 0) {
        vfs_write(fd, start, size);
        vfs_close(fd);
        log_info("Kernel: Loaded %s (%d bytes)", path, (uint32_t)size);
    } else {
        log_error("Kernel: Failed to open %s for writing", path);
    }
}

void kernel_main(uint64_t magic, uint64_t addr) {
    serial_init();
    serial_puts("Kernel starting...\n");

    log_init();
    idt_init();
    log_info("Test magic print: 0x%x", 0x2BADB002);
    
    log_info("AstraFlux OS: kernel loaded");
    log_info("AstraFlux OS: владелец системы — cit_quantum");

    uint64_t mem_upper = 0;
    void* mmap_addr = NULL;
    uint32_t mmap_length = 0;

    if (magic == 0x2BADB002) {
        log_info("Multiboot 1 detected, magic: 0x%x, addr: 0x%x", magic, (uint32_t)addr);
        multiboot_info_t* mbi = (multiboot_info_t*)(uint64_t)addr;
        
        // Hex dump MBI for debug
        uint32_t* mbi_raw = (uint32_t*)(uint64_t)addr;
        for (int i = 0; i < 12; i++) {
            log_debug("MBI[%d]: %08x %08x %08x %08x", i*16, mbi_raw[i*4], mbi_raw[i*4+1], mbi_raw[i*4+2], mbi_raw[i*4+3]);
            if (i == 2) i = 12; // Just dump first 48 bytes
        }

        log_info("MBI Flags: 0x%x", mbi->flags);
        log_info("MBI Mods Count: %d, Mods Addr: 0x%x", mbi->mods_count, mbi->mods_addr);
        mem_upper = mbi->mem_upper;
        mmap_addr = (void*)(uint64_t)mbi->mmap_addr;
        mmap_length = mbi->mmap_length;
        log_info("Mmap Addr: 0x%lx, Mmap Length: %d", (uint64_t)mmap_addr, mmap_length);

        if ((mbi->flags & (1 << 2)) && mbi->cmdline) {
            const char* cmd = (const char*)(uint64_t)mbi->cmdline;
            size_t len = strlen(cmd);
            if (len >= sizeof(boot_cmdline)) len = sizeof(boot_cmdline) - 1;
            memcpy(boot_cmdline, cmd, len);
            boot_cmdline[len] = '\0';
            boot_cmdline_set = 1;
            log_info("MB1: Boot cmdline: %s", boot_cmdline);
        }
        
        /* Initialize Framebuffer if available */
        if (mbi->flags & (1 << 12)) {
            log_info("MB1: Framebuffer info available at 0x%lx", mbi->framebuffer_addr);
            log_info("MB1: Resolution: %dx%dx%d, Pitch: %d", 
                     mbi->framebuffer_width, mbi->framebuffer_height, 
                     mbi->framebuffer_bpp, mbi->framebuffer_pitch);
            extern void fb_init_info(uint64_t addr, uint32_t width, uint32_t height, uint32_t pitch, uint32_t bpp);
            fb_init_info(mbi->framebuffer_addr, mbi->framebuffer_width, mbi->framebuffer_height, mbi->framebuffer_pitch, mbi->framebuffer_bpp);
        } else {
            log_warn("MB1: Framebuffer info NOT available (Flag 12 is 0)");
            if (mbi->flags & (1 << 11)) {
                log_info("MB1: VBE info available instead");
            }
        }
    } else if (magic == 0x36d76289) {
        log_info("Multiboot 2 detected, magic: 0x%lx, addr: 0x%lx", magic, addr);
        struct multiboot2_info* info = (struct multiboot2_info*)addr;
        log_info("Multiboot 2 info size: %d", info->total_size);
        
        uint8_t* tag_ptr = (uint8_t*)(addr + 8);
        while (1) {
            struct multiboot2_tag* tag = (struct multiboot2_tag*)tag_ptr;
            if (tag->type == MULTIBOOT2_TAG_TYPE_END) break;

            log_debug("MB2 Tag: addr=0x%lx, type=%d, size=%d", (uint64_t)tag, tag->type, tag->size);
            
            if (tag->type == MULTIBOOT2_TAG_TYPE_BASIC_MEMINFO) {
                struct multiboot2_tag_basic_meminfo* mem = (void*)tag;
                mem_upper = mem->mem_upper;
                log_info("MB2: Upper memory: %d KB", mem_upper);
            } else if (tag->type == MULTIBOOT2_TAG_TYPE_MMAP) {
                struct multiboot2_tag_mmap* mmap_tag = (void*)tag;
                mmap_addr = mmap_tag->entries;
                mmap_length = mmap_tag->size - sizeof(struct multiboot2_tag_mmap);
                log_info("MB2: Memory map found, length: %d", mmap_length);
            } else if (tag->type == MULTIBOOT2_TAG_TYPE_FRAMEBUFFER) {
                struct multiboot2_tag_framebuffer* fb = (void*)tag;
                log_info("MB2: Framebuffer tag found! Address: 0x%lx, %dx%d", fb->common_addr, fb->common_width, fb->common_height);
                extern void fb_init_info(uint64_t addr, uint32_t width, uint32_t height, uint32_t pitch, uint32_t bpp);
                fb_init_info(fb->common_addr, fb->common_width, fb->common_height, fb->common_pitch, fb->common_bpp);
            } else if (tag->type == MULTIBOOT2_TAG_TYPE_CMDLINE) {
                struct multiboot2_tag_string* s = (void*)tag;
                size_t len = s->size - sizeof(struct multiboot2_tag);
                if (len >= sizeof(boot_cmdline)) len = sizeof(boot_cmdline) - 1;
                memcpy(boot_cmdline, s->string, len);
                boot_cmdline[len] = '\0';
                boot_cmdline_set = 1;
                log_info("MB2: Boot cmdline: %s", boot_cmdline);
            }
            
            tag_ptr += (tag->size + 7) & ~7;
        }
    } else {
        log_error("Unknown boot protocol magic: 0x%x at addr 0x%x", (uint32_t)magic, (uint32_t)addr);
        // Fallback or halt
    }

    /* Initialize Physical Memory Manager */
    uint64_t mem_size = (mem_upper + 1024) * 1024;
    if (mem_upper == 0) mem_size = 128 * 1024 * 1024; // Fallback to 128MB if info missing
    
    // Find safe location for PMM bitmap (after kernel and modules)
    uint64_t reserved_end = (uint64_t)&kernel_end;
    if (magic == 0x2BADB002) {
        multiboot_info_t* mbi = (multiboot_info_t*)addr;
        if (mbi->flags & (1 << 3)) {
            multiboot_module_t* mods = (multiboot_module_t*)(uint64_t)mbi->mods_addr;
            for (uint32_t i = 0; i < mbi->mods_count; i++) {
                if (mods[i].mod_end > reserved_end) reserved_end = mods[i].mod_end;
            }
            // Also account for the module structures themselves
            uint64_t mods_structures_end = mbi->mods_addr + mbi->mods_count * sizeof(multiboot_module_t);
            if (mods_structures_end > reserved_end) reserved_end = mods_structures_end;
        }
    } else if (magic == 0x36d76289) {
        struct multiboot2_tag* tag;
        for (tag = (struct multiboot2_tag*)(addr + 8);
             tag->type != MULTIBOOT2_TAG_TYPE_END;
             tag = (struct multiboot2_tag*)((uint8_t*)tag + ((tag->size + 7) & ~7))) {
            if (tag->type == MULTIBOOT2_TAG_TYPE_MODULE) {
                struct multiboot2_tag_module* mod = (struct multiboot2_tag_module*)tag;
                if (mod->mod_end > reserved_end) reserved_end = mod->mod_end;
            }
        }
        // Account for MBI itself
        uint32_t mbi_size = *(uint32_t*)addr;
        if (addr + mbi_size > reserved_end) reserved_end = addr + mbi_size;
    }

    void* bitmap_addr = (void*)((reserved_end + 4095) & ~4095);
    log_info("PMM: Bitmap placed at %p (after reserved boot data)", bitmap_addr);
    pmm_init(mem_size, bitmap_addr);
    
    pmm_mark_used((uint64_t)&gdt64);
    // idt is static in idt.c, we'll mark it later or it's in BSS anyway

    if (mmap_addr && mmap_length > 0) {
        if (magic == 0x2BADB002) {
            uint8_t* p = (uint8_t*)mmap_addr;
            while (p < (uint8_t*)mmap_addr + mmap_length) {
                multiboot_mmap_entry_t* entry = (multiboot_mmap_entry_t*)p;
                if (entry->type == 1) { // Available
                    log_info("Available region: 0x%lx - 0x%lx", entry->addr, entry->addr + entry->len);
                    for (uint64_t a = entry->addr; a < entry->addr + entry->len; a += 4096) {
                        pmm_mark_free(a);
                    }
                }
                p += entry->size + 4;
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

    // Reserve Multiboot Info and Modules
    if (magic == 0x2BADB002) {
        multiboot_info_t* mbi = (multiboot_info_t*)addr;
        pmm_mark_used(addr); // Info struct
        if (mbi->flags & (1 << 3)) {
            multiboot_module_t* mods = (multiboot_module_t*)(uint64_t)mbi->mods_addr;
            for (uint32_t i = 0; i < mbi->mods_count; i++) {
                for (uint64_t a = mods[i].mod_start; a < mods[i].mod_end; a += 4096) {
                    pmm_mark_used(a & ~4095);
                }
            }
        }
    }

    // Reserve bitmap and ref_counts memory
    uint64_t bitmap_size = (mem_size / 4096 + 7) / 8;
    uint64_t ref_counts_size = (mem_size / 4096) * sizeof(uint16_t);
    uint64_t total_pmm_meta_size = bitmap_size + ref_counts_size;
    for (uint64_t a = (uint64_t)bitmap_addr; a < (uint64_t)bitmap_addr + total_pmm_meta_size; a += 4096) {
        pmm_mark_used(a);
    }

    // Reserve Multiboot modules memory
    if (magic == 0x2BADB002) {
        multiboot_info_t* mbi = (multiboot_info_t*)addr;
        if (mbi->flags & (1 << 3)) {
            multiboot_module_t* mod = (multiboot_module_t*)(uint64_t)mbi->mods_addr;
            for (uint32_t i = 0; i < mbi->mods_count; i++) {
                for (uint64_t a = mod[i].mod_start; a < mod[i].mod_end; a += 4096) {
                    pmm_mark_used(a);
                }
            }
        }
    } else if (magic == 0x36d76289) {
        struct multiboot2_tag* tag;
        for (tag = (struct multiboot2_tag*)(addr + 8);
             tag->type != MULTIBOOT2_TAG_TYPE_END;
             tag = (struct multiboot2_tag*)((uint8_t*)tag + ((tag->size + 7) & ~7))) {
            
            log_debug("MB2 Tag: Type %d, Size %d", tag->type, tag->size);

            if (tag->type == MULTIBOOT2_TAG_TYPE_MODULE) {
                struct multiboot2_tag_module* mod = (void*)tag;
                for (uint64_t a = mod->mod_start; a < mod->mod_end; a += 4096) {
                    pmm_mark_used(a);
                }
            } else if (tag->type == MULTIBOOT2_TAG_TYPE_FRAMEBUFFER) {
                struct multiboot2_tag_framebuffer* fb = (void*)tag;
                log_info("MB2: Framebuffer tag found! Address: 0x%lx", fb->common_addr);
                extern void fb_init_info(uint64_t addr, uint32_t width, uint32_t height, uint32_t pitch, uint32_t bpp);
                fb_init_info(fb->common_addr, fb->common_width, fb->common_height, fb->common_pitch, fb->common_bpp);
            }
        }
    }

    vmm_init();
    heap_init();
    shm_init();

    /* Initialize VFS - now it can use kmalloc safely */
    vfs_init();

    /* Initialize TTY/Console */
    console_init();
    pty_init_system(); // Create multiple PTY pairs

    log_info("Memory and Core systems initialized");
    log_info("Kernel start: 0x%lx, end: 0x%lx", (uint64_t)&kernel_start, (uint64_t)&kernel_end);
    log_info("GDT base: 0x%lx, IDT base: 0x%lx", (uint64_t)&gdt64, (uint64_t)&idt);

    gdt_ptr.limit = (uint16_t)((uint64_t)&gdt64_end - (uint64_t)&gdt64 - 1);
    gdt_ptr.base = (uint64_t)&gdt64;
    load_gdt(&gdt_ptr);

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
    mouse_init();

    log_info("AstraFlux OS: Kernel initialized successfully");

    /* Handle Multiboot Modules (load into RAMFS) */
    vfs_mkdir("/bin");
    if (magic == 0x2BADB002) {
        multiboot_info_t* mbi = (multiboot_info_t*)addr;
        if (mbi->flags & (1 << 3)) {
            log_info("Kernel: Found %d Multiboot 1 modules", mbi->mods_count);
            multiboot_module_t* mod = (multiboot_module_t*)(uint64_t)mbi->mods_addr;
            
            // Hex dump first 128 bytes of modules structure for debug
            uint32_t* raw = (uint32_t*)(uint64_t)mbi->mods_addr;
            for (int j = 0; j < 8; j++) {
                log_debug("ModsAddr[%d]: %08x %08x %08x %08x", j*16, raw[j*4], raw[j*4+1], raw[j*4+2], raw[j*4+3]);
            }

            for (uint32_t i = 0; i < mbi->mods_count; i++) {
                char* cmdline = (char*)(uint64_t)mod[i].string;
                void* start = (void*)(uint64_t)mod[i].mod_start;
                size_t size = mod[i].mod_end - mod[i].mod_start;
                load_module(i, cmdline, start, size);
            }
        }
    } else if (magic == 0x36d76289) {
        struct multiboot2_tag* tag;
        int i = 0;
        for (tag = (struct multiboot2_tag*)(addr + 8);
             tag->type != MULTIBOOT2_TAG_TYPE_END;
             tag = (struct multiboot2_tag*)((uint8_t*)tag + ((tag->size + 7) & ~7))) {
            if (tag->type == MULTIBOOT2_TAG_TYPE_MODULE) {
                struct multiboot2_tag_module* mod = (struct multiboot2_tag_module*)tag;
                log_debug("MB2: Found module tag at 0x%lx, mod_start=0x%x, mod_end=0x%x", 
                          (uint64_t)tag, mod->mod_start, mod->mod_end);
                load_module(i++, mod->cmdline, (void*)(uint64_t)mod->mod_start, mod->mod_end - mod->mod_start);
            }
        }
    }
    
    /* Enable Interrupts */
    log_info("Kernel: Enabling interrupts...");
    sti();

    /* Load init process */
    log_info("Kernel: Loading processes on VTs...");
    
    task_t* init_task = elf_load_task("/bin/flex.elf");
    if (init_task) {
        task_setup_standard_fds(init_task, "/dev/tty0");
    } else {
        log_error("Kernel: Failed to load /bin/flex.elf as init");
    }

    // Start FLEX shell on tty1
    task_t* shell2 = elf_load_task("/bin/flex.elf");
    if (shell2) {
        task_setup_standard_fds(shell2, "/dev/tty1");
    }
    
    // Start FLEX shell on tty2
    task_t* shell3 = elf_load_task("/bin/flex.elf");
    if (shell3) {
        task_setup_standard_fds(shell3, "/dev/tty2");
    }

    int gui_safe = gui_safe_mode_requested();
    int gui_env_ok = 0;

    if (gui_safe) {
        const char* msg = "Графический интерфейс отключен (безопасный режим, код 0xE001)\n";
        log_warn("ENV GUARD: GUI safe mode requested, GUI will not be started (error 0x%X)", GUI_ENV_ERROR_CODE);
        int fd = vfs_open("/dev/tty0", 0);
        if (fd >= 0) {
            vfs_write(fd, msg, strlen(msg));
            vfs_close(fd);
        } else {
            serial_puts(msg);
        }
    } else {
        gui_env_ok = gui_env_verify();
        if (!gui_env_ok) {
            const char* msg = "Система не может быть запущена в данном окружении (код 0xE001)\n";
            log_error("ENV GUARD: GUI environment invalid, disabling GUI (error 0x%X)", GUI_ENV_ERROR_CODE);
            int fd = vfs_open("/dev/tty0", 0);
            if (fd >= 0) {
                vfs_write(fd, msg, strlen(msg));
                vfs_close(fd);
            } else {
                serial_puts(msg);
            }
        }
    }

    if (!gui_safe && gui_env_ok) {
        extern int fb_available;
        if (fb_available) {
            log_info("Kernel: Framebuffer is available, starting composer...");
        } else {
            log_error("Kernel: Framebuffer is NOT available! Composer will likely fail.");
        }

        task_t* comp_task = elf_load_task("/bin/composer.elf");
        if (comp_task) {
            task_setup_standard_fds(comp_task, "/dev/tty3");
            log_info("Kernel: Composer started, PID %d", comp_task->id);
        } else {
            log_error("Kernel: Failed to load /bin/composer.elf");
        }

        task_t* explorer_task = elf_load_task("/bin/explorer.elf");
        if (explorer_task) {
            task_setup_standard_fds(explorer_task, "/dev/tty3");
            log_info("Kernel: Explorer started, PID %d", explorer_task->id);
        } else {
            log_error("Kernel: Failed to load /bin/explorer.elf");
        }
    } else {
        log_info("Kernel: GUI is disabled (safe mode or invalid environment)");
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

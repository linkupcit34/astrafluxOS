#include <stdint.h>
#include "arch/x86_64/idt.h"
#include "multiboot2.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "mm/heap.h"
#include "task.h"
#include "syscall.h"
#include "fs/vfs.h"
#include "drivers/timer.h"
#include "drivers/keyboard.h"
#include "drivers/serial.h"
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

void kernel_main(uint64_t magic, uint64_t addr) {
    /* Initialize Serial for early debugging */
    serial_init();
    serial_puts("Kernel starting...\n");

    /* Initialize GDT first to have a stable environment */
    gdt_ptr.limit = (uint16_t)((uint64_t)&gdt64_end - (uint64_t)&gdt64 - 1);
    gdt_ptr.base = (uint64_t)&gdt64;
    load_gdt(&gdt_ptr);

    /* Initialize Logger and VGA */
    log_init();
    
    log_info("AstraFlux OS: kernel loaded");

    uint64_t mem_upper = 0;
    void* mmap_addr = NULL;
    uint32_t mmap_length = 0;

    if (magic == 0x2BADB002) {
        log_info("Multiboot 1 detected, magic: 0x%lx, addr: 0x%lx", magic, addr);
        multiboot_info_t* mbi = (multiboot_info_t*)addr;
        mem_upper = mbi->mem_upper;
        mmap_addr = (void*)(uint64_t)mbi->mmap_addr;
        mmap_length = mbi->mmap_length;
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

    /* Reserve kernel memory and bitmap */
    uint64_t bitmap_size = (mem_size / 4096 + 7) / 8;
    for (uint64_t a = (uint64_t)&kernel_start; a < (uint64_t)bitmap_addr + bitmap_size; a += 4096) {
        pmm_mark_used(a);
    }

    /* Initialize Virtual Memory Manager */
    vmm_init();

    /* Initialize Heap */
    heap_init();

    /* Initialize VFS - now it can use kmalloc safely */
    vfs_init();

    /* Initialize IDT */
    idt_init();
    pmm_mark_used((uint64_t)&idt);

    log_info("Memory and Core systems initialized");

    /* Initialize Multitasking */
    task_init();

    /* Initialize Syscalls */
    syscall_init();

    /* Initialize Drivers */
    timer_init(100);
    keyboard_init();

    log_info("AstraFlux OS: Kernel initialized successfully");
    
    /* Enable interrupts */
    __asm__ volatile("sti");

    /* Create test tasks */
    task_create(test_task_a);
    task_create(test_task_b);

    while(1) {
        __asm__ volatile("hlt");
    }
}

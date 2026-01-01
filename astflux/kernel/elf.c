#include "elf.h"
#include "mm/vmm.h"
#include "mm/pmm.h"
#include "mm/heap.h"
#include "fs/vfs.h"
#include "task.h"
#include "log.h"
#include "lib/string.h"

int elf_load(const char* path) {
    vfs_node_t* node = vfs_open(path, 0);
    if (!node) {
        log_error("ELF: Could not open file %s", path);
        return -1;
    }

    elf64_header_t header;
    if (vfs_read(node, 0, sizeof(elf64_header_t), (uint8_t*)&header) != sizeof(elf64_header_t)) {
        log_error("ELF: Could not read header from %s", path);
        return -1;
    }

    if (*(uint32_t*)header.e_ident != ELF_MAGIC) {
        log_error("ELF: Invalid magic in %s", path);
        return -1;
    }

    log_info("ELF: Loading %s, entry point: 0x%x", path, header.e_entry);

    // Create new address space
    uint64_t* pml4 = vmm_create_address_space();
    if (!pml4) return -1;

    // Read program headers
    elf64_phdr_t* phdirs = kmalloc(header.e_phnum * sizeof(elf64_phdr_t));
    vfs_read(node, header.e_phoff, header.e_phnum * sizeof(elf64_phdr_t), (uint8_t*)phdirs);

    for (int i = 0; i < header.e_phnum; i++) {
        if (phdirs[i].p_type == PT_LOAD) {
            log_debug("ELF: Loading segment %d at 0x%x (size: 0x%x)", i, phdirs[i].p_vaddr, phdirs[i].p_memsz);
            
            // Map pages for this segment
            uint64_t flags = VMM_USER;
            if (phdirs[i].p_flags & PF_W) flags |= VMM_WRITABLE;
            
            uint64_t start_addr = phdirs[i].p_vaddr & ~0xFFFULL;
            uint64_t end_addr = (phdirs[i].p_vaddr + phdirs[i].p_memsz + PAGE_SIZE - 1) & ~0xFFFULL;
            
            for (uint64_t addr = start_addr; addr < end_addr; addr += PAGE_SIZE) {
                // Check if already mapped (could happen with multiple segments in same page)
                if (!vmm_is_mapped(pml4, addr)) {
                    void* phys = pmm_alloc_page();
                    memset(phys, 0, PAGE_SIZE);
                    vmm_map(pml4, addr, (uint64_t)phys, flags | VMM_WRITABLE); // Map as writable for loading
                }
            }

            // Load data into the newly mapped memory
            uint64_t* old_pml4 = vmm_get_current_pml4();
            vmm_switch_pml4(pml4);
            
            vfs_read(node, phdirs[i].p_offset, phdirs[i].p_filesz, (uint8_t*)phdirs[i].p_vaddr);
            
            // Zero out remaining memory (BSS)
            if (phdirs[i].p_memsz > phdirs[i].p_filesz) {
                memset((void*)(phdirs[i].p_vaddr + phdirs[i].p_filesz), 0, phdirs[i].p_memsz - phdirs[i].p_filesz);
            }
            
            vmm_switch_pml4(old_pml4);

            // After loading, we should ideally set the correct permissions (remove WRITABLE if not needed)
            // For now we keep it simple.
        }
    }

    kfree(phdirs);

    // Create a user stack
    uint64_t user_stack_top = 0x00007FFFFFFFF000ULL;
    uint64_t user_stack_base = user_stack_top - (16 * PAGE_SIZE);
    for (uint64_t addr = user_stack_base; addr < user_stack_top; addr += PAGE_SIZE) {
        void* phys = pmm_alloc_page();
        vmm_map(pml4, addr, (uint64_t)phys, VMM_USER | VMM_WRITABLE);
    }

    // Create new task
    task_t* task = task_create_user(header.e_entry, user_stack_top, pml4);
    
    log_info("ELF: %s loaded successfully. PID: %d, Entry: 0x%x", path, task->id, header.e_entry);

    return 0;
}

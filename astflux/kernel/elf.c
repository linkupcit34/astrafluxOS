#include "elf.h"
#include "mm/vmm.h"
#include "mm/pmm.h"
#include "mm/heap.h"
#include "fs/vfs.h"
#include "task.h"
#include "log.h"
#include "lib/string.h"

task_t* elf_load_task(const char* path) {
    vfs_node_t* node = vfs_lookup(path);
    if (!node) {
        log_error("ELF: Could not find file %s", path);
        return NULL;
    }

    elf64_header_t header;
    if (node->ops->read(node, 0, sizeof(elf64_header_t), (uint8_t*)&header) != sizeof(elf64_header_t)) {
        log_error("ELF: Could not read header from %s", path);
        return NULL;
    }

    if (*(uint32_t*)header.e_ident != ELF_MAGIC) {
        log_error("ELF: Invalid magic in %s", path);
        return NULL;
    }

    log_info("ELF: Loading %s, entry point: 0x%lx", path, header.e_entry);

    // Create new address space
    uint64_t* pml4 = vmm_create_address_space();
    if (!pml4) return NULL;

    // Read program headers
    elf64_phdr_t* phdirs = kmalloc(header.e_phnum * sizeof(elf64_phdr_t));
    node->ops->read(node, header.e_phoff, header.e_phnum * sizeof(elf64_phdr_t), (uint8_t*)phdirs);

    uint64_t max_addr = 0;
    for (int i = 0; i < header.e_phnum; i++) {
        if (phdirs[i].p_type == PT_LOAD) {
            log_debug("ELF: Loading segment %d at 0x%lx (size: 0x%lx)", i, phdirs[i].p_vaddr, phdirs[i].p_memsz);
            
            uint64_t start_addr = phdirs[i].p_vaddr & ~0xFFFULL;
            uint64_t end_addr = (phdirs[i].p_vaddr + phdirs[i].p_memsz + PAGE_SIZE - 1) & ~0xFFFULL;
            
            if (end_addr > max_addr) max_addr = end_addr;

            for (uint64_t addr = start_addr; addr < end_addr; addr += PAGE_SIZE) {
                void* phys = pmm_alloc_page();
                if (!phys) {
                    log_error("ELF: Failed to allocate physical page for segment");
                    kfree(phdirs);
                    return NULL;
                }
                memset(phys, 0, PAGE_SIZE);
                uint64_t flags = VMM_USER | VMM_PRESENT;
                if (phdirs[i].p_flags & 2) flags |= VMM_WRITABLE; // PF_W = 2

                vmm_map(pml4, addr, (uint64_t)phys, flags);

                // Calculate how much to read from file into this page
                uint64_t page_offset = 0;
                if (addr < phdirs[i].p_vaddr) {
                    page_offset = phdirs[i].p_vaddr - addr;
                }
                
                uint64_t file_offset_in_segment = (addr + page_offset) - phdirs[i].p_vaddr;
                if (file_offset_in_segment < phdirs[i].p_filesz) {
                    uint64_t to_read = phdirs[i].p_filesz - file_offset_in_segment;
                    if (to_read > (PAGE_SIZE - page_offset)) {
                        to_read = PAGE_SIZE - page_offset;
                    }
                    
                    node->ops->read(node, phdirs[i].p_offset + file_offset_in_segment, to_read, (uint8_t*)phys + page_offset);
                }
            }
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
    
    // Set heap boundaries
    task->heap_start = max_addr;
    task->heap_end = max_addr;

    // Set task name from path
    const char* filename = path;
    const char* last_slash = strrchr(path, '/');
    if (last_slash) filename = last_slash + 1;
    strncpy(task->name, filename, sizeof(task->name) - 1);

    log_info("ELF: %s loaded successfully. PID: %d, Entry: 0x%lx", path, task->id, header.e_entry);

    return task;
}

int elf_load(const char* path) {
    return elf_load_task(path) ? 0 : -1;
}

int elf_exec(const char* path, char* const argv[]) {
    vfs_node_t* node = vfs_lookup(path);
    if (!node) {
        log_error("ELF: Could not find file %s", path);
        return -1;
    }

    elf64_header_t header;
    if (node->ops->read(node, 0, sizeof(elf64_header_t), (uint8_t*)&header) != sizeof(elf64_header_t)) {
        log_error("ELF: Could not read header from %s", path);
        return -1;
    }

    if (*(uint32_t*)header.e_ident != ELF_MAGIC) {
        log_error("ELF: Invalid magic in %s", path);
        return -1;
    }

    // Create new address space
    uint64_t* pml4 = vmm_create_address_space();
    if (!pml4) return -1;

    // Read program headers
    elf64_phdr_t* phdirs = kmalloc(header.e_phnum * sizeof(elf64_phdr_t));
    node->ops->read(node, header.e_phoff, header.e_phnum * sizeof(elf64_phdr_t), (uint8_t*)phdirs);

    uint64_t max_addr = 0;
    for (int i = 0; i < header.e_phnum; i++) {
        if (phdirs[i].p_type == PT_LOAD) {
            log_debug("ELF Exec: Loading segment %d at 0x%lx (size: 0x%lx)", i, phdirs[i].p_vaddr, phdirs[i].p_memsz);
            
            uint64_t start_addr = phdirs[i].p_vaddr & ~0xFFFULL;
            uint64_t end_addr = (phdirs[i].p_vaddr + phdirs[i].p_memsz + PAGE_SIZE - 1) & ~0xFFFULL;
            
            if (end_addr > max_addr) max_addr = end_addr;

            for (uint64_t addr = start_addr; addr < end_addr; addr += PAGE_SIZE) {
                void* phys = pmm_alloc_page();
                if (!phys) {
                    log_error("ELF Exec: Failed to allocate page");
                    vmm_destroy_address_space(pml4);
                    kfree(phdirs);
                    return -1;
                }
                memset(phys, 0, PAGE_SIZE);
                // Map as writable first to allow loading
                vmm_map(pml4, addr, (uint64_t)phys, VMM_USER | VMM_WRITABLE);
            }

            // Read data into the new address space
            uint64_t* old_pml4 = vmm_get_current_pml4();
            vmm_switch_pml4(pml4);
            
            // We use a safe read: page by page to avoid issues with non-contiguous mappings if any
            // Actually, vmm_map guarantees it's contiguous in virtual space
            size_t read_bytes = node->ops->read(node, phdirs[i].p_offset, phdirs[i].p_filesz, (uint8_t*)phdirs[i].p_vaddr);
            if (read_bytes != phdirs[i].p_filesz) {
                log_error("ELF Exec: Failed to read segment data (read %d, expected %d)", (uint32_t)read_bytes, (uint32_t)phdirs[i].p_filesz);
            }

            if (phdirs[i].p_memsz > phdirs[i].p_filesz) {
                memset((void*)(phdirs[i].p_vaddr + phdirs[i].p_filesz), 0, phdirs[i].p_memsz - phdirs[i].p_filesz);
            }
            vmm_switch_pml4(old_pml4);

            // Now set correct flags for the segment
            uint64_t final_flags = VMM_USER | VMM_PRESENT;
            if (phdirs[i].p_flags & PF_W) final_flags |= VMM_WRITABLE;
            if (!(phdirs[i].p_flags & PF_X)) {
                // NX bit could be set here if supported
            }

            for (uint64_t addr = start_addr; addr < end_addr; addr += PAGE_SIZE) {
                // Update flags without re-allocating
                vmm_map(pml4, addr, vmm_get_phys(pml4, addr), final_flags);
            }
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

    // --- Prepare Stack with argv ---
    int argc = 0;
    if (argv) {
        while (argv[argc]) argc++;
    }

    uint64_t* old_pml4 = vmm_get_current_pml4();
    vmm_switch_pml4(pml4);

    uint64_t stack_ptr = user_stack_top;
    uint64_t* argv_ptrs = kmalloc(argc * sizeof(uint64_t));
    
    // Copy strings
    for (int i = argc - 1; i >= 0; i--) {
        size_t len = strlen(argv[i]) + 1;
        stack_ptr -= len;
        memcpy((void*)stack_ptr, argv[i], len);
        argv_ptrs[i] = stack_ptr;
    }

    // Align stack
    stack_ptr &= ~0xFULL;

    // Push argv pointers
    stack_ptr -= sizeof(uint64_t);
    *(uint64_t*)stack_ptr = 0; // NULL

    for (int i = argc - 1; i >= 0; i--) {
        stack_ptr -= sizeof(uint64_t);
        *(uint64_t*)stack_ptr = argv_ptrs[i];
    }

    // Push argc
    stack_ptr -= sizeof(uint64_t);
    *(uint64_t*)stack_ptr = (uint64_t)argc;

    kfree(argv_ptrs);
    
    // Switch to the new address space permanently for this task
    vmm_switch_pml4(pml4);

    // Update current task
    task_t* current = task_get_current();
    
    // Set task name from path
    const char* filename = path;
    const char* last_slash = strrchr(path, '/');
    if (last_slash) filename = last_slash + 1;
    strncpy(current->name, filename, sizeof(current->name) - 1);

    uint64_t* old_pml4_to_free = current->pml4;
    current->pml4 = pml4;
    current->heap_start = max_addr;
    current->heap_end = max_addr;
    
    if (old_pml4_to_free && old_pml4_to_free != vmm_get_kernel_pml4()) {
        // Since we already switched to the new PML4, we can free the old one
        // But wait, the current stack we are using is likely in the old PML4 if it was a user stack
        // However, syscalls use the kernel stack, which is in the kernel's identity mapping (shared)
        vmm_destroy_address_space(old_pml4_to_free);
    }
    
    extern uint64_t exec_new_rip;
    extern uint64_t exec_new_rsp;
    exec_new_rip = header.e_entry;
    exec_new_rsp = stack_ptr;
    
    return 0xDEADBEEF; 
}

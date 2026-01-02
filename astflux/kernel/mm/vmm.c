#include "vmm.h"
#include "pmm.h"
#include "lib/string.h"
#include "task.h"
#include "log.h"

static uint64_t* kernel_pml4 = NULL;

extern uint64_t kernel_start;
extern uint64_t kernel_end;

// Helper to get index for each level
#define PML4_INDEX(addr) (((addr) >> 39) & 0x1FF)
#define PDPT_INDEX(addr) (((addr) >> 30) & 0x1FF)
#define PD_INDEX(addr)   (((addr) >> 21) & 0x1FF)
#define PT_INDEX(addr)   (((addr) >> 12) & 0x1FF)

// Helper to extract physical address from entry (clearing flags)
#define ENTRY_ADDR(entry) ((entry) & 0x000FFFFFFFFFF000ULL)

static uint64_t* get_next_level(uint64_t* current_level, uint64_t index, uint64_t flags) {
    if (!(current_level[index] & VMM_PRESENT)) {
        // Allocate a new table
        void* new_table = pmm_alloc_page();
        if (!new_table) return NULL;
        
        memset(new_table, 0, PAGE_SIZE);
        current_level[index] = (uint64_t)new_table | VMM_PRESENT | flags;
    }
    return (uint64_t*)ENTRY_ADDR(current_level[index]);
}

void vmm_map(uint64_t* pml4, uint64_t virt, uint64_t phys, uint64_t flags) {
    if (!pml4) return;

    uint64_t* pdpt = get_next_level(pml4, PML4_INDEX(virt), flags);
    if (!pdpt) return;

    uint64_t* pd = get_next_level(pdpt, PDPT_INDEX(virt), flags);
    if (!pd) return;

    uint64_t* pt = get_next_level(pd, PD_INDEX(virt), flags);
    if (!pt) return;
    
    pt[PT_INDEX(virt)] = (phys & 0x000FFFFFFFFFF000ULL) | VMM_PRESENT | flags;
}

void vmm_unmap(uint64_t* pml4, uint64_t virt) {
    uint64_t* pdpt = (uint64_t*)ENTRY_ADDR(pml4[PML4_INDEX(virt)]);
    if (!pdpt) return;
    
    uint64_t* pd = (uint64_t*)ENTRY_ADDR(pdpt[PDPT_INDEX(virt)]);
    if (!pd) return;
    
    uint64_t* pt = (uint64_t*)ENTRY_ADDR(pd[PD_INDEX(virt)]);
    if (!pt) return;
    
    pt[PT_INDEX(virt)] = 0;
    // In a real OS, we should also check if the tables are empty and free them.
    // And don't forget to invalidate the TLB (invlpg).
}

void vmm_switch_pml4(uint64_t* pml4) {
    __asm__ volatile("mov %0, %%cr3" : : "r"(pml4) : "memory");
}

uint64_t* vmm_get_current_pml4(void) {
    uint64_t* pml4;
    __asm__ volatile("mov %%cr3, %0" : "=r"(pml4));
    return pml4;
}

uint64_t* vmm_get_kernel_pml4(void) {
    return kernel_pml4;
}

uint64_t* vmm_create_address_space(void) {
    uint64_t* pml4 = (uint64_t*)pmm_alloc_page();
    if (!pml4) return NULL;
    memset(pml4, 0, PAGE_SIZE);

    // Copy kernel identity mapping (first 1GB)
    // In our case, this is just the first entry in PML4
    pml4[0] = kernel_pml4[0];
    
    return pml4;
}

void vmm_destroy_address_space(uint64_t* pml4) {
    if (!pml4 || pml4 == kernel_pml4) return;

    // We only traverse indices that are NOT the identity mapping (index 0)
    for (int i = 1; i < 512; i++) {
        if (pml4[i] & VMM_PRESENT) {
            uint64_t* pdpt = (uint64_t*)ENTRY_ADDR(pml4[i]);
            for (int j = 0; j < 512; j++) {
                if (pdpt[j] & VMM_PRESENT) {
                    uint64_t* pd = (uint64_t*)ENTRY_ADDR(pdpt[j]);
                    for (int k = 0; k < 512; k++) {
                        if (pd[k] & VMM_PRESENT) {
                            if (!(pd[k] & VMM_HUGEPAGE)) {
                                uint64_t* pt = (uint64_t*)ENTRY_ADDR(pd[k]);
                                for (int l = 0; l < 512; l++) {
                                    if (pt[l] & VMM_PRESENT) {
                                        pmm_free_page((void*)ENTRY_ADDR(pt[l]));
                                    }
                                }
                                pmm_free_page(pt);
                            }
                        }
                    }
                    pmm_free_page(pd);
                }
            }
            pmm_free_page(pdpt);
        }
    }
    pmm_free_page(pml4);
}

int vmm_is_mapped(uint64_t* pml4, uint64_t virt) {
    if (!(pml4[PML4_INDEX(virt)] & VMM_PRESENT)) return 0;
    uint64_t* pdpt = (uint64_t*)ENTRY_ADDR(pml4[PML4_INDEX(virt)]);
    
    if (!(pdpt[PDPT_INDEX(virt)] & VMM_PRESENT)) return 0;
    uint64_t* pd = (uint64_t*)ENTRY_ADDR(pdpt[PDPT_INDEX(virt)]);
    
    if (!(pd[PD_INDEX(virt)] & VMM_PRESENT)) return 0;
    uint64_t* pt = (uint64_t*)ENTRY_ADDR(pd[PD_INDEX(virt)]);
    
    return (pt[PT_INDEX(virt)] & VMM_PRESENT) ? 1 : 0;
}

uint64_t* vmm_clone_address_space(uint64_t* src_pml4) {
    if (!src_pml4) return NULL;

    uint64_t* dest_pml4 = vmm_create_address_space();
    if (!dest_pml4) return NULL;

    // We skip index 0 (kernel identity mapping) as vmm_create_address_space already copied it
    for (int i = 1; i < 512; i++) {
        if (src_pml4[i] & VMM_PRESENT) {
            uint64_t* src_pdpt = (uint64_t*)ENTRY_ADDR(src_pml4[i]);
            uint64_t* dest_pdpt = (uint64_t*)pmm_alloc_page();
            memset(dest_pdpt, 0, PAGE_SIZE);
            dest_pml4[i] = (uint64_t)dest_pdpt | (src_pml4[i] & 0xFFF);

            for (int j = 0; j < 512; j++) {
                if (src_pdpt[j] & VMM_PRESENT) {
                    uint64_t* src_pd = (uint64_t*)ENTRY_ADDR(src_pdpt[j]);
                    uint64_t* dest_pd = (uint64_t*)pmm_alloc_page();
                    memset(dest_pd, 0, PAGE_SIZE);
                    dest_pdpt[j] = (uint64_t)dest_pd | (src_pdpt[j] & 0xFFF);

                    for (int k = 0; k < 512; k++) {
                        if (src_pd[k] & VMM_PRESENT) {
                            if (src_pd[k] & VMM_HUGEPAGE) {
                                // For simplicity, we don't support cloning hugepages yet or just copy them
                                dest_pd[k] = src_pd[k];
                            } else {
                                uint64_t* src_pt = (uint64_t*)ENTRY_ADDR(src_pd[k]);
                                uint64_t* dest_pt = (uint64_t*)pmm_alloc_page();
                                memset(dest_pt, 0, PAGE_SIZE);
                                dest_pd[k] = (uint64_t)dest_pt | (src_pd[k] & 0xFFF);

                                for (int l = 0; l < 512; l++) {
                                            if (src_pt[l] & VMM_PRESENT) {
                                                // If it's a writable page, mark it as COW in both
                                                if (src_pt[l] & VMM_WRITABLE) {
                                                    src_pt[l] &= ~VMM_WRITABLE;
                                                    src_pt[l] |= VMM_COW;
                                                }
                                                
                                                // Map the same physical page and increment ref count
                                                uint64_t phys_addr = ENTRY_ADDR(src_pt[l]);
                                                pmm_ref_page((void*)phys_addr);
                                                dest_pt[l] = src_pt[l];
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Flush TLB in current process to apply RO flags
            __asm__ volatile("mov %%cr3, %%rax; mov %%rax, %%cr3" ::: "rax");

            return dest_pml4;
        }

        int vmm_handle_page_fault(uint64_t fault_addr, uint64_t error_code) {
             // error_code bit 1 is set if it was a write
             if (!(error_code & 0x2)) {
                 return -1; // Not a write fault
             }

             task_t* current = task_get_current();
             if (!current) return -1;
             uint64_t* pml4 = (uint64_t*)((uint64_t)current->pml4);
            
            // Traverse page tables to find the PTE
            uint64_t pml4_idx = (fault_addr >> 39) & 0x1FF;
            uint64_t pdpt_idx = (fault_addr >> 30) & 0x1FF;
            uint64_t pd_idx = (fault_addr >> 21) & 0x1FF;
            uint64_t pt_idx = (fault_addr >> 12) & 0x1FF;

            if (!(pml4[pml4_idx] & VMM_PRESENT)) return -1;
            uint64_t* pdpt = (uint64_t*)ENTRY_ADDR(pml4[pml4_idx]);
            
            if (!(pdpt[pdpt_idx] & VMM_PRESENT)) return -1;
            uint64_t* pd = (uint64_t*)ENTRY_ADDR(pdpt[pdpt_idx]);
            
            if (!(pd[pd_idx] & VMM_PRESENT)) return -1;
            uint64_t* pt = (uint64_t*)ENTRY_ADDR(pd[pd_idx]);
            
            if (!(pt[pt_idx] & VMM_PRESENT)) return -1;
            
            uint64_t pte = pt[pt_idx];
            if (!(pte & VMM_COW)) {
                return -1; // Not a COW page
            }

            // Perform Copy-On-Write
            uint64_t old_phys_addr = ENTRY_ADDR(pte);
            
            if (pmm_get_ref_count((void*)old_phys_addr) > 1) {
                // More than one process using this page, allocate new one
                void* new_page = pmm_alloc_page();
                if (!new_page) return -1; // Out of memory

                // Copy data from old page to new page
                // Note: old_phys_addr is a physical address. We need to access it.
                // In AstraFlux, the first 1GB is identity mapped. 
                // If phys_addr > 1GB, we might have issues.
                // Assuming we can access physical addresses directly for now or they are mapped.
                memcpy(new_page, (void*)old_phys_addr, PAGE_SIZE);

                // Update PTE: remove COW, add WRITABLE, set new physical address
                pt[pt_idx] = (uint64_t)new_page | (pte & 0xFFF & ~VMM_COW) | VMM_WRITABLE;
                
                // Decrement ref count of old page
                pmm_free_page((void*)old_phys_addr);
            } else {
                // Only this process is using the page, just make it writable
                pt[pt_idx] = (pte & ~VMM_COW) | VMM_WRITABLE;
            }

            // Flush TLB for this address
            __asm__ volatile("invlpg (%0)" :: "r"(fault_addr) : "memory");

            return 0; // Handled
        }

void vmm_init(void) {
    // Allocate the kernel's PML4
    kernel_pml4 = (uint64_t*)pmm_alloc_page();
    if (!kernel_pml4) {
        log_error("VMM: Failed to allocate kernel PML4");
        return;
    }
    memset(kernel_pml4, 0, PAGE_SIZE);

    log_info("VMM: Identity mapping kernel (1GB using 2MB pages)...");

    // Identity map the first 1GB using 2MB pages to be fast and efficient
    // 1GB needs 1 PDPT entry and 512 PD entries.
    uint64_t* pdpt = (uint64_t*)pmm_alloc_page();
    if (!pdpt) {
        log_error("VMM: Failed to allocate PDPT");
        return;
    }
    memset(pdpt, 0, PAGE_SIZE);
    kernel_pml4[0] = (uint64_t)pdpt | VMM_PRESENT | VMM_WRITABLE;

    uint64_t* pd = (uint64_t*)pmm_alloc_page();
    if (!pd) {
        log_error("VMM: Failed to allocate PD");
        return;
    }
    memset(pd, 0, PAGE_SIZE);
    pdpt[0] = (uint64_t)pd | VMM_PRESENT | VMM_WRITABLE;

    for (uint64_t i = 0; i < 512; i++) {
        uint64_t phys = i * 0x200000; // 2MB
        pd[i] = phys | VMM_PRESENT | VMM_WRITABLE | VMM_HUGEPAGE;
    }

    vmm_switch_pml4(kernel_pml4);
    log_info("VMM: Paging activated (Identity Map 1GB)");
}

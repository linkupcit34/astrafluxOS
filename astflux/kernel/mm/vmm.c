#include "vmm.h"
#include "pmm.h"
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "../lib/string.h"
#include "../task.h"
#include "../log.h"
#include "../drivers/video/fb.h"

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
    uint64_t entry = current_level[index];
    if (!(entry & VMM_PRESENT)) {
        // Allocate a new table
        void* new_table = pmm_alloc_page();
        if (!new_table) return NULL;
        
        memset(new_table, 0, PAGE_SIZE);
        current_level[index] = (uint64_t)new_table | VMM_PRESENT | flags;
    } else {
        // Entry already exists
        if (entry & VMM_HUGEPAGE) {
            // Split huge page into 4KB pages
            void* new_table = pmm_alloc_page();
            if (!new_table) return NULL;
            memset(new_table, 0, PAGE_SIZE);
            
            uint64_t* pt = (uint64_t*)new_table;
            uint64_t phys_base = ENTRY_ADDR(entry);
            uint64_t old_flags = (entry & 0xFFF) & ~VMM_HUGEPAGE;
            
            for (int i = 0; i < 512; i++) {
                pt[i] = (phys_base + i * PAGE_SIZE) | old_flags;
            }
            
            current_level[index] = (uint64_t)new_table | VMM_PRESENT | flags;
        } else {
            // Just ensure flags (like VMM_USER) are added to the table entry
            current_level[index] |= flags;
        }
    }
    return (uint64_t*)ENTRY_ADDR(current_level[index]);
}

void vmm_map(uint64_t* pml4, uint64_t virt, uint64_t phys, uint64_t flags) {
    if (!pml4) return;

    uint64_t* pdpt = get_next_level(pml4, PML4_INDEX(virt), flags);
    if (!pdpt) {
        log_error("VMM: Failed to allocate PDPT for 0x%lx", virt);
        return;
    }

    uint64_t* pd = get_next_level(pdpt, PDPT_INDEX(virt), flags);
    if (!pd) {
        log_error("VMM: Failed to allocate PD for 0x%lx", virt);
        return;
    }

    uint64_t* pt = get_next_level(pd, PD_INDEX(virt), flags);
    if (!pt) {
        log_error("VMM: Failed to allocate PT for 0x%lx", virt);
        return;
    }
    
    // We overwrite the entry to allow changing flags (e.g., removing WRITABLE)
    pt[PT_INDEX(virt)] = (phys & 0x000FFFFFFFFFF000ULL) | VMM_PRESENT | flags;
    
    // Invalidate TLB for this address
    __asm__ volatile("invlpg (%0)" :: "r"(virt) : "memory");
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

    // Copy the first 256 entries from kernel_pml4 (0-511GB)
    // We need a deep copy for pml4[0] because it contains the identity mapping
    // which we might want to override with user-specific mappings.
    // For simplicity and isolation, we'll deep copy only pml4[0] for now,
    // and let other user entries (1-255) be allocated on demand by vmm_map.
    
    if (kernel_pml4[0] & VMM_PRESENT) {
        uint64_t* src_pdpt = (uint64_t*)ENTRY_ADDR(kernel_pml4[0]);
        uint64_t* dest_pdpt = (uint64_t*)pmm_alloc_page();
        if (!dest_pdpt) {
            pmm_free_page(pml4);
            return NULL;
        }
        memset(dest_pdpt, 0, PAGE_SIZE);
        pml4[0] = (uint64_t)dest_pdpt | (kernel_pml4[0] & 0xFFF & ~VMM_USER);
        // Note: We DO NOT set VMM_USER here for the identity map by default, 
        // so user-mode cannot access kernel memory. vmm_map will add VMM_USER 
        // to specific levels as needed for user addresses.

        // Copy PDPT entries
        for (int i = 0; i < 512; i++) {
            if (src_pdpt[i] & VMM_PRESENT) {
                uint64_t* src_pd = (uint64_t*)ENTRY_ADDR(src_pdpt[i]);
                uint64_t* dest_pd = (uint64_t*)pmm_alloc_page();
                if (!dest_pd) continue;
                memset(dest_pd, 0, PAGE_SIZE);
                dest_pdpt[i] = (uint64_t)dest_pd | (src_pdpt[i] & 0xFFF & ~VMM_USER);

                for (int j = 0; j < 512; j++) {
                    if (src_pd[j] & VMM_PRESENT) {
                        if (src_pd[j] & VMM_HUGEPAGE) {
                            // Copy hugepage entry directly, but remove USER flag
                            dest_pd[j] = src_pd[j] & ~VMM_USER;
                        } else {
                            // It's a PT, copy it
                            uint64_t* src_pt = (uint64_t*)ENTRY_ADDR(src_pd[j]);
                            uint64_t* dest_pt = (uint64_t*)pmm_alloc_page();
                            if (!dest_pt) continue;
                            memset(dest_pt, 0, PAGE_SIZE);
                            dest_pd[j] = (uint64_t)dest_pt | (src_pd[j] & 0xFFF & ~VMM_USER);
                            
                            for (int k = 0; k < 512; k++) {
                                if (src_pt[k] & VMM_PRESENT) {
                                    // Copy PT entry but remove USER flag to isolate kernel
                                    dest_pt[k] = src_pt[k] & ~VMM_USER;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    
    // Share the kernel PML4 entries (256-511)
    for (int i = 256; i < 512; i++) {
        if (kernel_pml4[i] & VMM_PRESENT) {
            pml4[i] = kernel_pml4[i];
        }
    }
    
    return pml4;
}

void vmm_destroy_address_space(uint64_t* pml4) {
    if (!pml4 || pml4 == kernel_pml4) return;

    // We only free entries that are not shared with the kernel.
    // In vmm_create_address_space, we deep-copied pml4[0].
    // Entries 1-255 are currently unused but could contain user mappings (stack/libs).
    // Entries 256-511 are shared kernel mappings.
    
    fb_info_t* fb = fb_get_info();
    uint64_t fb_start = 0;
    uint64_t fb_end = 0;
    if (fb) {
        fb_start = fb->address;
        fb_end = fb->address + (fb->height * fb->pitch);
    }

    for (int i = 0; i < 256; i++) {
        if (pml4[i] & VMM_PRESENT) {
            uint64_t* pdpt = (uint64_t*)ENTRY_ADDR(pml4[i]);
            
            for (int j = 0; j < 512; j++) {
                if (pdpt[j] & VMM_PRESENT) {
                    uint64_t* pd = (uint64_t*)ENTRY_ADDR(pdpt[j]);
                    
                    for (int k = 0; k < 512; k++) {
                        if (pd[k] & VMM_PRESENT) {
                            if (!(pd[k] & VMM_HUGEPAGE)) {
                                uint64_t* pt = (uint64_t*)ENTRY_ADDR(pd[k]);
                                
                                // Free physical pages only if they are user pages
                                // or if they are not part of the kernel's identity map.
                                // The identity mapping is first 1GB, which is pdpt[0] in pml4[0].
                                for (int l = 0; l < 512; l++) {
                                    if (pt[l] & VMM_PRESENT) {
                                        uint64_t phys = ENTRY_ADDR(pt[l]);
                                        if (fb && phys >= fb_start && phys < fb_end) {
                                            continue;
                                        }
                                        if (i == 0 && j == 0) {
                                            if (!(pt[l] & VMM_USER)) {
                                                continue;
                                            }
                                            if (phys < 0x1000000) {
                                                continue;
                                            }
                                        }
                                        pmm_free_page((void*)phys);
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

uint64_t vmm_get_phys(uint64_t* pml4, uint64_t virt) {
    if (!(pml4[PML4_INDEX(virt)] & VMM_PRESENT)) return 0;
    uint64_t* pdpt = (uint64_t*)ENTRY_ADDR(pml4[PML4_INDEX(virt)]);
    
    if (!(pdpt[PDPT_INDEX(virt)] & VMM_PRESENT)) return 0;
    uint64_t* pd = (uint64_t*)ENTRY_ADDR(pdpt[PDPT_INDEX(virt)]);
    
    if (!(pd[PD_INDEX(virt)] & VMM_PRESENT)) return 0;
    uint64_t* pt = (uint64_t*)ENTRY_ADDR(pd[PD_INDEX(virt)]);
    
    if (!(pt[PT_INDEX(virt)] & VMM_PRESENT)) return 0;
    return ENTRY_ADDR(pt[PT_INDEX(virt)]) | (virt & 0xFFF);
}

uint64_t* vmm_clone_address_space(uint64_t* src_pml4) {
    if (!src_pml4) return NULL;

    uint64_t* dest_pml4 = vmm_create_address_space();
    if (!dest_pml4) return NULL;

    // Process all user-space entries (0-255)
    // Note: pml4[0] already exists in dest_pml4 due to vmm_create_address_space,
    // but we need to clone any user-mode mappings within it.
    for (int i = 0; i < 256; i++) {
        if (src_pml4[i] & VMM_PRESENT) {
            uint64_t* src_pdpt = (uint64_t*)ENTRY_ADDR(src_pml4[i]);
            uint64_t* dest_pdpt;

            if (i == 0 && (dest_pml4[i] & VMM_PRESENT)) {
                dest_pdpt = (uint64_t*)ENTRY_ADDR(dest_pml4[i]);
            } else {
                dest_pdpt = (uint64_t*)pmm_alloc_page();
                if (!dest_pdpt) return NULL;
                memset(dest_pdpt, 0, PAGE_SIZE);
                dest_pml4[i] = (uint64_t)dest_pdpt | (src_pml4[i] & 0xFFF);
            }

            for (int j = 0; j < 512; j++) {
                if (src_pdpt[j] & VMM_PRESENT) {
                    uint64_t* src_pd = (uint64_t*)ENTRY_ADDR(src_pdpt[j]);
                    uint64_t* dest_pd;

                    if (dest_pdpt[j] & VMM_PRESENT) {
                        dest_pd = (uint64_t*)ENTRY_ADDR(dest_pdpt[j]);
                    } else {
                        dest_pd = (uint64_t*)pmm_alloc_page();
                        if (!dest_pd) return NULL;
                        memset(dest_pd, 0, PAGE_SIZE);
                        dest_pdpt[j] = (uint64_t)dest_pd | (src_pdpt[j] & 0xFFF);
                    }

                    for (int k = 0; k < 512; k++) {
                        if (src_pd[k] & VMM_PRESENT) {
                            if (src_pd[k] & VMM_HUGEPAGE) {
                                // Hugepages are currently treated as shared/read-only if they are user pages
                                // or just copied if they are kernel pages.
                                dest_pd[k] = src_pd[k];
                                if (src_pd[k] & VMM_USER) {
                                    // If we wanted COW for hugepages, we'd handle it here
                                }
                            } else {
                                uint64_t* src_pt = (uint64_t*)ENTRY_ADDR(src_pd[k]);
                                uint64_t* dest_pt;

                                if (dest_pd[k] & VMM_PRESENT) {
                                    dest_pt = (uint64_t*)ENTRY_ADDR(dest_pd[k]);
                                } else {
                                    dest_pt = (uint64_t*)pmm_alloc_page();
                                    if (!dest_pt) return NULL;
                                    memset(dest_pt, 0, PAGE_SIZE);
                                    dest_pd[k] = (uint64_t)dest_pt | (src_pd[k] & 0xFFF);
                                }

                                for (int l = 0; l < 512; l++) {
                                    if (src_pt[l] & VMM_PRESENT) {
                                        // Only mark as COW if it's a writable USER page.
                                        // Kernel pages should never be COW.
                                        if ((src_pt[l] & VMM_WRITABLE) && (src_pt[l] & VMM_USER)) {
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

    // Flush TLB in current process to apply RO/COW flags
    __asm__ volatile("mov %%cr3, %%rax; mov %%rax, %%cr3" ::: "rax");

    return dest_pml4;
}

    int vmm_handle_page_fault(uint64_t fault_addr, uint64_t error_code) {
        // Log detailed fault information
        uint64_t* pml4 = vmm_get_current_pml4();
        uint64_t pml4_idx = PML4_INDEX(fault_addr);
        uint64_t pdpt_idx = PDPT_INDEX(fault_addr);
        uint64_t pd_idx = PD_INDEX(fault_addr);
        uint64_t pt_idx = PT_INDEX(fault_addr);

        uint64_t pml4e = pml4[pml4_idx];
        uint64_t pdpte = 0, pde = 0, pte = 0;

        if (pml4e & VMM_PRESENT) {
            uint64_t* pdpt = (uint64_t*)ENTRY_ADDR(pml4e);
            pdpte = pdpt[pdpt_idx];
            if (pdpte & VMM_PRESENT) {
                uint64_t* pd = (uint64_t*)ENTRY_ADDR(pdpte);
                pde = pd[pd_idx];
                if (pde & VMM_PRESENT && !(pde & VMM_HUGEPAGE)) {
                    uint64_t* pt = (uint64_t*)ENTRY_ADDR(pde);
                    pte = pt[pt_idx];
                }
            }
        }

        log_debug("VMM: Page Fault at 0x%lx, Error: 0x%lx", fault_addr, error_code);
        log_debug("VMM: Levels - PML4E: 0x%lx, PDPTE: 0x%lx, PDE: 0x%lx, PTE: 0x%lx", pml4e, pdpte, pde, pte);

        // 1. Check for missing USER bit if it's a user-space address and it's a protection violation
        if ((error_code & 0x1) && (fault_addr < 0x800000000000ULL)) {
            bool fixed = false;
            if (!(pml4e & VMM_USER)) { pml4[pml4_idx] |= VMM_USER; fixed = true; }
            if (pdpte && !(pdpte & VMM_USER)) { ((uint64_t*)ENTRY_ADDR(pml4e))[pdpt_idx] |= VMM_USER; fixed = true; }
            if (pde && !(pde & VMM_USER)) { ((uint64_t*)ENTRY_ADDR(pdpte))[pd_idx] |= VMM_USER; fixed = true; }
            if (pte && !(pte & VMM_USER)) { ((uint64_t*)ENTRY_ADDR(pde))[pt_idx] |= VMM_USER; fixed = true; }
            
            if (fixed) {
                log_info("VMM: Fixed missing USER bit for 0x%lx", fault_addr);
                __asm__ volatile("invlpg (%0)" :: "r"(fault_addr) : "memory");
                return 0; // Retry instruction
            }
        }

        // 2. Handle Write Faults (COW)
        if (error_code & 0x2) {
            task_t* current = task_get_current();
            if (!current) return -1;
            
            // Traverse page tables to find the PTE using current task's PML4
            uint64_t* task_pml4 = (uint64_t*)current->pml4;
            if (!(task_pml4[pml4_idx] & VMM_PRESENT)) return -1;
            uint64_t* pdpt = (uint64_t*)ENTRY_ADDR(task_pml4[pml4_idx]);
            
            if (!(pdpt[pdpt_idx] & VMM_PRESENT)) return -1;
            uint64_t* pd = (uint64_t*)ENTRY_ADDR(pdpt[pdpt_idx]);
            
            if (!(pd[pd_idx] & VMM_PRESENT)) return -1;
            if (pd[pd_idx] & VMM_HUGEPAGE) return -1;
            
            uint64_t* pt = (uint64_t*)ENTRY_ADDR(pd[pd_idx]);
            if (!(pt[pt_idx] & VMM_PRESENT)) return -1;
            
            uint64_t current_pte = pt[pt_idx];
            if (current_pte & VMM_COW) {
                // Perform Copy-On-Write
                uint64_t old_phys_addr = ENTRY_ADDR(current_pte);
                
                // If this is the only process using this page, just make it writable
                if (pmm_get_ref_count((void*)old_phys_addr) == 1) {
                    pt[pt_idx] = (current_pte & ~VMM_COW) | VMM_WRITABLE | VMM_USER;
                } else {
                    // Otherwise, allocate a new page and copy content
                    void* new_page = pmm_alloc_page();
                    if (!new_page) {
                        log_error("VMM: Out of memory during COW at 0x%lx", fault_addr);
                        return -1;
                    }
                    
                    memcpy(new_page, (void*)old_phys_addr, PAGE_SIZE);
                    
                    // Update PTE: new address, keep flags but remove COW and add WRITABLE
                    uint64_t new_flags = (current_pte & 0xFFF & ~VMM_COW) | VMM_WRITABLE | VMM_USER;
                    pt[pt_idx] = (uint64_t)new_page | new_flags;
                    
                    // Decrease ref count of the old page
                    pmm_free_page((void*)old_phys_addr);
                }
                
                __asm__ volatile("invlpg (%0)" :: "r"(fault_addr) : "memory");
                log_debug("VMM: COW resolved for 0x%lx", fault_addr);
                return 0;
            }
        }

        // 3. If we got here, it's an unhandled fault
        if (!(error_code & 0x1)) {
            log_error("VMM: Page not present at 0x%lx, error code: 0x%lx", fault_addr, error_code);
        } else {
            log_error("VMM: Unhandled protection violation at 0x%lx, error code: 0x%lx", fault_addr, error_code);
        }
        return -1;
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

    // First 16MB: use 4KB pages to allow fine-grained protection
    for (uint64_t i = 0; i < 8; i++) { // 16MB = 8 * 2MB
        uint64_t* pt = (uint64_t*)pmm_alloc_page();
        memset(pt, 0, PAGE_SIZE);
        pd[i] = (uint64_t)pt | VMM_PRESENT | VMM_WRITABLE;

        for (uint64_t j = 0; j < 512; j++) {
            uint64_t phys = (i * 0x200000) + (j * 0x1000);
            // Identity map everything as supervisor only.
            pt[j] = phys | VMM_PRESENT | VMM_WRITABLE;
        }
    }

    // Remaining 1GB: use 2MB hugepages
    for (uint64_t i = 8; i < 512; i++) {
        uint64_t phys = i * 0x200000; // 2MB
        pd[i] = phys | VMM_PRESENT | VMM_WRITABLE | VMM_HUGEPAGE;
    }

    vmm_switch_pml4(kernel_pml4);
    log_info("VMM: Paging activated (Identity Map 1GB)");
}

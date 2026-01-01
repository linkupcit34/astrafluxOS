#include "vmm.h"
#include "pmm.h"
#include "lib/string.h"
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

uint64_t* vmm_create_address_space(void) {
    uint64_t* pml4 = (uint64_t*)pmm_alloc_page();
    if (!pml4) return NULL;
    memset(pml4, 0, PAGE_SIZE);

    // Copy kernel identity mapping (first 1GB)
    // In our case, this is just the first entry in PML4
    pml4[0] = kernel_pml4[0];
    
    return pml4;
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

void vmm_init(void) {
    // Allocate the kernel's PML4
    kernel_pml4 = (uint64_t*)pmm_alloc_page();
    memset(kernel_pml4, 0, PAGE_SIZE);

    log_info("VMM: Identity mapping kernel...");

    // Identity map the first 1GB to keep things simple and stable for now
    // This includes the kernel, the bitmap, and all currently used memory.
    // Use VMM_PRESENT | VMM_WRITABLE for all identity mappings
    for (uint64_t addr = 0; addr < 0x40000000; addr += PAGE_SIZE) {
        vmm_map(kernel_pml4, addr, addr, VMM_WRITABLE);
    }

    // Ensure kernel identity mapping is preserved in the first entry of ALL address spaces.
    // Our kernel is currently at 1MB, so it's always in the first 512GB (PML4[0]).

    vmm_switch_pml4(kernel_pml4);
    log_info("VMM: Paging activated (Identity Map 1GB)");
}

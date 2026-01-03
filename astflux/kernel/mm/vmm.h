#ifndef VMM_H
#define VMM_H

#include <stdint.h>
#include <stddef.h>

#define PAGE_SIZE 4096

// Page Table Entry Flags
#define VMM_PRESENT  (1ULL << 0)
#define VMM_WRITABLE (1ULL << 1)
#define VMM_USER     (1ULL << 2)
#define VMM_HUGEPAGE (1ULL << 7)
#define VMM_COW      (1ULL << 9)  /* Custom bit for Copy-On-Write */
#define VMM_NX       (1ULL << 63)

typedef uint64_t pml4_t[512];
typedef uint64_t pdpt_t[512];
typedef uint64_t pd_t[512];
typedef uint64_t pt_t[512];

/**
 * @brief Handles a page fault (Vector 14).
 * @param fault_addr The virtual address that caused the fault (from CR2).
 * @param error_code The error code pushed by the CPU.
 * @return 0 if the fault was handled (e.g., COW), -1 otherwise.
 */
int vmm_handle_page_fault(uint64_t fault_addr, uint64_t error_code);

/**
 * @brief Initializes the Virtual Memory Manager.
 */
void vmm_init(void);

/**
 * @brief Maps a physical address to a virtual address in the given PML4.
 */
void vmm_map(uint64_t* pml4, uint64_t virt, uint64_t phys, uint64_t flags);

/**
 * @brief Unmaps a virtual address.
 */
void vmm_unmap(uint64_t* pml4, uint64_t virt);

/**
 * @brief Switches to the given PML4 by loading it into CR3.
 */
void vmm_switch_pml4(uint64_t* pml4);

/**
 * @brief Returns the current PML4.
 */
uint64_t* vmm_get_current_pml4(void);

/**
 * @brief Returns the kernel's PML4.
 */
uint64_t* vmm_get_kernel_pml4(void);

/**
 * @brief Creates a new address space (PML4) with kernel mapping.
 */
uint64_t* vmm_create_address_space(void);

/**
 * @brief Destroys an address space and frees all user-level tables and pages.
 */
void vmm_destroy_address_space(uint64_t* pml4);

/**
 * @brief Checks if a virtual address is mapped.
 */
int vmm_is_mapped(uint64_t* pml4, uint64_t virt);

/**
 * @brief Returns the physical address for a given virtual address.
 */
uint64_t vmm_get_phys(uint64_t* pml4, uint64_t virt);

/**
 * @brief Clones an address space.
 */
uint64_t* vmm_clone_address_space(uint64_t* src_pml4);

#endif

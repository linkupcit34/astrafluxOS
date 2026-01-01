#ifndef VMM_H
#define VMM_H

#include <stdint.h>
#include <stddef.h>

#define PAGE_SIZE 4096

// Page Table Entry Flags
#define VMM_PRESENT  (1ULL << 0)
#define VMM_WRITABLE (1ULL << 1)
#define VMM_USER     (1ULL << 2)
#define VMM_NX       (1ULL << 63)

typedef uint64_t pml4_t[512];
typedef uint64_t pdpt_t[512];
typedef uint64_t pd_t[512];
typedef uint64_t pt_t[512];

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
 * @brief Creates a new address space (PML4) with kernel mapping.
 */
uint64_t* vmm_create_address_space(void);

/**
 * @brief Checks if a virtual address is mapped.
 */
int vmm_is_mapped(uint64_t* pml4, uint64_t virt);

#endif

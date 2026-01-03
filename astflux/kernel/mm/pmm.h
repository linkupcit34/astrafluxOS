#ifndef PMM_H
#define PMM_H

#include <stdint.h>

#define PAGE_SIZE 4096

void pmm_init(uint64_t mem_size, void* bitmap_addr);
void pmm_mark_used(uint64_t addr);
void pmm_mark_free(uint64_t addr);

void* pmm_alloc_page();
void pmm_free_page(void* addr);

/**
 * @brief Increments the reference count for a physical page.
 */
void pmm_ref_page(void* addr);

/**
 * @brief Returns the reference count for a physical page.
 */
uint16_t pmm_get_ref_count(void* addr);

uint64_t pmm_get_free_memory();
uint64_t pmm_get_used_memory();
uint64_t pmm_get_total_memory();

#endif

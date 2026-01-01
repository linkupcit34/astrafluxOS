#include "pmm.h"
#include "lib/string.h"

static uint8_t* bitmap;
static uint64_t total_pages;
static uint64_t free_pages;
static uint64_t used_pages;
static uint64_t last_checked_index = 0;

void pmm_init(uint64_t mem_size, void* bitmap_addr) {
    bitmap = (uint8_t*)bitmap_addr;
    total_pages = mem_size / PAGE_SIZE;
    free_pages = total_pages;
    used_pages = 0;

    /* Initially mark everything as used/reserved */
    memset(bitmap, 0xFF, (total_pages + 7) / 8);
}

void pmm_mark_used(uint64_t addr) {
    uint64_t page = addr / PAGE_SIZE;
    if (page >= total_pages) return;

    if (!(bitmap[page / 8] & (1 << (page % 8)))) {
        bitmap[page / 8] |= (1 << (page % 8));
        free_pages--;
        used_pages++;
    }
}

void pmm_mark_free(uint64_t addr) {
    uint64_t page = addr / PAGE_SIZE;
    if (page >= total_pages) return;

    if (bitmap[page / 8] & (1 << (page % 8))) {
        bitmap[page / 8] &= ~(1 << (page % 8));
        free_pages++;
        used_pages--;
    }
}

void* pmm_alloc_page() {
    for (uint64_t i = 0; i < total_pages; i++) {
        uint64_t idx = (last_checked_index + i) % total_pages;
        if (!(bitmap[idx / 8] & (1 << (idx % 8)))) {
            pmm_mark_used(idx * PAGE_SIZE);
            last_checked_index = idx;
            return (void*)(idx * PAGE_SIZE);
        }
    }
    return NULL; /* Out of memory */
}

void pmm_free_page(void* addr) {
    pmm_mark_free((uint64_t)addr);
}

uint64_t pmm_get_free_memory() {
    return free_pages * PAGE_SIZE;
}

uint64_t pmm_get_used_memory() {
    return used_pages * PAGE_SIZE;
}

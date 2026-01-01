#include "heap.h"
#include "vmm.h"
#include "pmm.h"
#include "lib/string.h"
#include "lib/spinlock.h"
#include "lib/io.h"
#include "log.h"

static heap_block_t* heap_start_block = NULL;
static uint64_t heap_current_end = HEAP_START;
static spinlock_t heap_lock = 0;

static void heap_coalesce(void) {
    heap_block_t* current = heap_start_block;
    while (current) {
        if (current->free && current->next && current->next->free) {
            current->size += sizeof(heap_block_t) + current->next->size;
            current->next = current->next->next;
            // Don't move to next, check if the new current->next can also be coalesced
            continue;
        }
        current = current->next;
    }
}

static int heap_expand(size_t size) {
    size_t pages_needed = (size + sizeof(heap_block_t) + PAGE_SIZE - 1) / PAGE_SIZE;
    
    for (size_t i = 0; i < pages_needed; i++) {
        void* phys = pmm_alloc_page();
        if (!phys) {
            log_error("Heap: Failed to allocate physical page for expansion (PMM OOM)");
            return 0;
        }
        
        vmm_map(vmm_get_current_pml4(), heap_current_end, (uint64_t)phys, VMM_WRITABLE);
        
        heap_block_t* new_block = (heap_block_t*)heap_current_end;
        new_block->size = PAGE_SIZE - sizeof(heap_block_t);
        new_block->free = 1;
        new_block->next = NULL;

        // Add to the end of the list
        if (!heap_start_block) {
            heap_start_block = new_block;
        } else {
            heap_block_t* last = heap_start_block;
            while (last->next) last = last->next;
            last->next = new_block;
        }

        heap_current_end += PAGE_SIZE;
    }

    heap_coalesce();
    
    return 1;
}

void heap_init(void) {
    cli();
    spin_lock(&heap_lock);
    // Map initial heap pages
    for (uint64_t i = 0; i < HEAP_INITIAL_SIZE; i += PAGE_SIZE) {
        void* phys = pmm_alloc_page();
        if (!phys) {
            log_error("Heap: Failed to allocate physical page during init");
            spin_unlock(&heap_lock);
            sti();
            return;
        }
        vmm_map(vmm_get_current_pml4(), HEAP_START + i, (uint64_t)phys, VMM_WRITABLE);
    }

    heap_start_block = (heap_block_t*)HEAP_START;
    heap_start_block->size = HEAP_INITIAL_SIZE - sizeof(heap_block_t);
    heap_start_block->next = NULL;
    heap_start_block->free = 1;
    
    heap_current_end = HEAP_START + HEAP_INITIAL_SIZE;

    log_info("Heap: Initialized at 0x40000000");
    spin_unlock(&heap_lock);
    sti();
}

void* kmalloc(size_t size) {
    if (size == 0) return NULL;

    // Align size to 8 bytes
    size = (size + 7) & ~7;

    cli();
    spin_lock(&heap_lock);

retry:
    heap_block_t* current = heap_start_block;
    while (current) {
        if (current->free && current->size >= size) {
            // Can we split this block?
            if (current->size >= size + sizeof(heap_block_t) + 8) {
                heap_block_t* new_block = (heap_block_t*)((uint8_t*)current + sizeof(heap_block_t) + size);
                new_block->size = current->size - size - sizeof(heap_block_t);
                new_block->next = current->next;
                new_block->free = 1;

                current->size = size;
                current->next = new_block;
            }
            current->free = 0;
            void* ptr = (void*)((uint8_t*)current + sizeof(heap_block_t));
            spin_unlock(&heap_lock);
            sti();
            return ptr;
        }
        current = current->next;
    }

    // No block found, try to expand
    if (heap_expand(size)) {
        goto retry;
    }

    log_error("Heap: Out of memory (kmalloc failed after expansion)");
    spin_unlock(&heap_lock);
    sti();
    return NULL;
}

void kfree(void* ptr) {
    if (!ptr) return;

    cli();
    spin_lock(&heap_lock);
    heap_block_t* block = (heap_block_t*)((uint8_t*)ptr - sizeof(heap_block_t));
    block->free = 1;

    // Coalesce free blocks
    heap_coalesce();
    spin_unlock(&heap_lock);
    sti();
}

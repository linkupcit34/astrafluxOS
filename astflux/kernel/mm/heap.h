#ifndef HEAP_H
#define HEAP_H

#include <stdint.h>
#include <stddef.h>

#define HEAP_START 0xFFFF800000000000ULL // Start of higher-half kernel space
#define HEAP_INITIAL_SIZE (1024 * 1024) // 1MB initial heap

typedef struct heap_block {
    size_t size;
    struct heap_block* next;
    int free;
} heap_block_t;

/**
 * @brief Initializes the kernel heap.
 */
void heap_init(void);

/**
 * @brief Allocates a block of memory of the given size.
 */
void* kmalloc(size_t size);

/**
 * @brief Frees a previously allocated block of memory.
 */
void kfree(void* ptr);

#endif

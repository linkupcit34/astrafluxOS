#include <stdint.h>
#include "../task.h"
#include "../mm/vmm.h"
#include "../mm/pmm.h"
#include "../log.h"
#include "../lib/string.h"

uint64_t sys_brk(uint64_t new_brk) {
    task_t* current = task_get_current();
    if (!current) return 0;

    // If new_brk is 0, return current heap end
    if (new_brk == 0) {
        return current->heap_end;
    }

    // Brk cannot be lower than heap_start
    if (new_brk < current->heap_start) {
        return current->heap_end;
    }

    uint64_t old_brk = current->heap_end;
    
    // Page align boundaries
    uint64_t old_brk_aligned = (old_brk + PAGE_SIZE - 1) & ~0xFFFULL;
    uint64_t new_brk_aligned = (new_brk + PAGE_SIZE - 1) & ~0xFFFULL;

    if (new_brk_aligned > old_brk_aligned) {
        // Expand heap
        for (uint64_t addr = old_brk_aligned; addr < new_brk_aligned; addr += PAGE_SIZE) {
            void* phys = pmm_alloc_page();
            if (!phys) {
                log_error("BRK: Out of memory expanding heap for task %d", current->id);
                // Should we rollback? For simplicity, we just return current heap_end
                return current->heap_end;
            }
            memset(phys, 0, PAGE_SIZE);
            vmm_map(current->pml4, addr, (uint64_t)phys, VMM_USER | VMM_WRITABLE | VMM_PRESENT);
        }
    } else if (new_brk_aligned < old_brk_aligned) {
        // Shrink heap (optional but good practice)
        for (uint64_t addr = new_brk_aligned; addr < old_brk_aligned; addr += PAGE_SIZE) {
            uint64_t phys = vmm_get_phys(current->pml4, addr);
            if (phys) {
                pmm_free_page((void*)phys);
            }
            vmm_unmap(current->pml4, addr);
        }
    }

    current->heap_end = new_brk;
    return current->heap_end;
}

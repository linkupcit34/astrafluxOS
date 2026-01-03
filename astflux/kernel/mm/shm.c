#include "shm.h"
#include "pmm.h"
#include "vmm.h"
#include "../task.h"
#include "../lib/spinlock.h"
#include "../lib/string.h"
#include "../log.h"

static shm_segment_t shm_segments[MAX_SHM_SEGMENTS];
static spinlock_t shm_lock;
static int next_shmid = 1;

void shm_init(void) {
    memset(shm_segments, 0, sizeof(shm_segments));
    shm_lock = 0;
    log_info("SHM: Shared Memory manager initialized");
}

int sys_shmget(int key, size_t size, int flags) {
    spin_lock(&shm_lock);

    // If key is not IPC_PRIVATE, look for existing segment
    if (key != 0) {
        for (int i = 0; i < MAX_SHM_SEGMENTS; i++) {
            if (shm_segments[i].id != 0 && shm_segments[i].key == key) {
                spin_unlock(&shm_lock);
                return shm_segments[i].id;
            }
        }
    }

    // Create new segment
    int slot = -1;
    for (int i = 0; i < MAX_SHM_SEGMENTS; i++) {
        if (shm_segments[i].id == 0) {
            slot = i;
            break;
        }
    }

    if (slot == -1) {
        spin_unlock(&shm_lock);
        return -1;
    }

    // Align size to page size
    size = (size + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    int num_pages = size / PAGE_SIZE;

    // For now, we assume contiguous allocation for simplicity.
    // In a real OS, we'd use a list of pages.
    // But our PMM is very simple, so we just alloc one page at a time.
    // Let's allocate pages and keep track of them.
    // To keep it simple for AstraFlux, we'll only support single-page SHM for now,
    // OR we need a way to allocate contiguous physical memory.
    
    // TODO: Implement contiguous PMM allocation.
    // For now, let's just allocate one page to test the mechanism.
    void* phys = pmm_alloc_page();
    if (!phys) {
        spin_unlock(&shm_lock);
        return -1;
    }

    shm_segments[slot].id = next_shmid++;
    shm_segments[slot].key = key;
    shm_segments[slot].phys_addr = (uint64_t)phys;
    shm_segments[slot].size = PAGE_SIZE; // Fixed to one page for now
    shm_segments[slot].ref_count = 0;

    int id = shm_segments[slot].id;
    spin_unlock(&shm_lock);
    
    log_info("SHM: Created segment %d (phys: %p, size: %d)", id, phys, PAGE_SIZE);
    return id;
}

void* sys_shmat(int shmid, const void* addr, int flags) {
    spin_lock(&shm_lock);

    int slot = -1;
    for (int i = 0; i < MAX_SHM_SEGMENTS; i++) {
        if (shm_segments[i].id == shmid) {
            slot = i;
            break;
        }
    }

    if (slot == -1) {
        spin_unlock(&shm_lock);
        return (void*)-1;
    }

    task_t* current = task_get_current();
    
    pmm_ref_page((void*)shm_segments[slot].phys_addr);
    
    // Find a free virtual address in user space (e.g., above 0x40000000)
    // For now, let's use a fixed range for SHM: 0x700000000000
    uint64_t virt = 0x700000000000 + (shmid * PAGE_SIZE);
    
    vmm_map(current->pml4, virt, shm_segments[slot].phys_addr, VMM_PRESENT | VMM_WRITABLE | VMM_USER);
    
    shm_segments[slot].ref_count++;
    spin_unlock(&shm_lock);

    log_info("SHM: Attached segment %d to virt %p for task %d", shmid, virt, current->id);
    return (void*)virt;
}

int sys_shmdt(const void* addr) {
    uint64_t virt = (uint64_t)addr;
    if (virt < 0x700000000000) return -1;

    int shmid = (virt - 0x700000000000) / PAGE_SIZE;
    
    spin_lock(&shm_lock);
    
    int slot = -1;
    for (int i = 0; i < MAX_SHM_SEGMENTS; i++) {
        if (shm_segments[i].id == shmid) {
            slot = i;
            break;
        }
    }

    if (slot == -1) {
        spin_unlock(&shm_lock);
        return -1;
    }

    task_t* current = task_get_current();
    vmm_unmap(current->pml4, virt);
    
    shm_segments[slot].ref_count--;
    
    // If ref_count reaches 0 and it was marked for deletion, we could free it here.
    // For now, we'll rely on shmctl(IPC_RMID).

    spin_unlock(&shm_lock);
    log_info("SHM: Detached segment %d from virt %p for task %d", shmid, virt, current->id);
    return 0;
}

int sys_shmctl(int shmid, int cmd, void* buf) {
    spin_lock(&shm_lock);

    int slot = -1;
    for (int i = 0; i < MAX_SHM_SEGMENTS; i++) {
        if (shm_segments[i].id == shmid) {
            slot = i;
            break;
        }
    }

    if (slot == -1) {
        spin_unlock(&shm_lock);
        return -1;
    }

    if (cmd == IPC_RMID) {
        // In a real system, we'd wait for ref_count == 0.
        // For AstraFlux, we'll just free the physical page if ref_count is 0,
        // or mark it for deletion.
        if (shm_segments[slot].ref_count == 0) {
            pmm_free_page((void*)shm_segments[slot].phys_addr);
            shm_segments[slot].id = 0;
            shm_segments[slot].key = 0;
            log_info("SHM: Removed segment %d", shmid);
        } else {
            // Mark for deletion - not fully implemented yet
            log_warn("SHM: Cannot remove segment %d, ref_count = %d", shmid, shm_segments[slot].ref_count);
            spin_unlock(&shm_lock);
            return -1;
        }
    }

    spin_unlock(&shm_lock);
    return 0;
}

#ifndef SHM_H
#define SHM_H

#include <stdint.h>
#include <stddef.h>

#define MAX_SHM_SEGMENTS 128
#define SHM_NAME_MAX 32

// IPC Commands
#define IPC_RMID 0
#define IPC_STAT 1
#define IPC_SET  2

typedef struct {
    int id;
    uint64_t phys_addr;
    size_t size;
    int ref_count;
    char name[SHM_NAME_MAX];
    int key; // For shmget(key, ...)
} shm_segment_t;

/**
 * @brief Initializes the Shared Memory manager.
 */
void shm_init(void);

/**
 * @brief Creates or gets a shared memory segment.
 * @param key Segment key (IPC_PRIVATE for new anonymous)
 * @param size Size in bytes
 * @param flags Creation flags
 * @return shmid or negative error code.
 */
int sys_shmget(int key, size_t size, int flags);

/**
 * @brief Attaches a shared memory segment to the current process.
 * @param shmid Segment ID
 * @param addr Requested address (NULL for any)
 * @param flags Attach flags
 * @return Virtual address or (void*)-1.
 */
void* sys_shmat(int shmid, const void* addr, int flags);

/**
 * @brief Detaches a shared memory segment from the current process.
 * @param addr Virtual address
 * @return 0 on success, -1 on error.
 */
int sys_shmdt(const void* addr);

/**
 * @brief Control operations on shared memory.
 * @param shmid Segment ID
 * @param cmd Command
 * @param buf Buffer for information
 * @return 0 on success, -1 on error.
 */
int sys_shmctl(int shmid, int cmd, void* buf);

#endif

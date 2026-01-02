#ifndef PIPE_H
#define PIPE_H

#include "vfs.h"
#include "task.h"
#include "lib/spinlock.h"

#define PIPE_BUF_SIZE 4096

typedef struct {
    uint8_t buffer[PIPE_BUF_SIZE];
    size_t read_pos;
    size_t write_pos;
    size_t count;
    
    wait_queue_t read_wait;
    wait_queue_t write_wait;
    
    int readers;
    int writers;
    
    spinlock_t lock;
} pipe_t;

/**
 * @brief Creates a new pipe and returns two file descriptors.
 */
int sys_pipe(int fds[2]);

/**
 * @brief Internal function to create a pipe node.
 */
vfs_node_t* pipe_create_node(void);

#endif

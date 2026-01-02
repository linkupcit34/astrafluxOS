#include "pipe.h"
#include "mm/heap.h"
#include "lib/string.h"
#include "log.h"
#include "task.h"

static size_t pipe_read(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer) {
    pipe_t* pipe = (pipe_t*)node->private_data;
    size_t bytes_read = 0;

    while (bytes_read < size) {
        spin_lock(&pipe->lock);

        if (pipe->count == 0) {
            // Nothing to read
            if (pipe->writers == 0) {
                // No writers left, EOF
                spin_unlock(&pipe->lock);
                return bytes_read;
            }

            // Block until data available
            spin_unlock(&pipe->lock);
            task_sleep(&pipe->read_wait);
            continue;
        }

        // Read data
        while (pipe->count > 0 && bytes_read < size) {
            buffer[bytes_read++] = pipe->buffer[pipe->read_pos];
            pipe->read_pos = (pipe->read_pos + 1) % PIPE_BUF_SIZE;
            pipe->count--;
        }

        // Wake up writers
        task_wakeup(&pipe->write_wait);
        spin_unlock(&pipe->lock);

        // If we've read anything, we can return now or continue if we need more
        if (bytes_read > 0) return bytes_read;
    }

    return bytes_read;
}

static size_t pipe_write(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer) {
    pipe_t* pipe = (pipe_t*)node->private_data;
    size_t bytes_written = 0;

    if (pipe->readers == 0) {
        // No readers left, broken pipe
        // In a real OS, we should send SIGPIPE
        return -1; 
    }

    while (bytes_written < size) {
        spin_lock(&pipe->lock);

        if (pipe->count == PIPE_BUF_SIZE) {
            // Buffer full
            if (pipe->readers == 0) {
                spin_unlock(&pipe->lock);
                return -1;
            }

            // Block until space available
            spin_unlock(&pipe->lock);
            task_sleep(&pipe->write_wait);
            continue;
        }

        // Write data
        while (pipe->count < PIPE_BUF_SIZE && bytes_written < size) {
            pipe->buffer[pipe->write_pos] = buffer[bytes_written++];
            pipe->write_pos = (pipe->write_pos + 1) % PIPE_BUF_SIZE;
            pipe->count++;
        }

        // Wake up readers
        task_wakeup(&pipe->read_wait);
        spin_unlock(&pipe->lock);

        if (bytes_written > 0) return bytes_written;
    }

    return bytes_written;
}

static int pipe_close(vfs_file_t* file) {
    vfs_node_t* node = file->node;
    pipe_t* pipe = (pipe_t*)node->private_data;
    
    spin_lock(&pipe->lock);
    
    if (file->flags == 0) { // O_RDONLY
        pipe->readers--;
    } else { // O_WRONLY
        pipe->writers--;
    }
    
    // Wake up everyone because state changed (no more readers/writers)
    task_wakeup(&pipe->read_wait);
    task_wakeup(&pipe->write_wait);
    
    if (pipe->readers == 0 && pipe->writers == 0) {
        log_info("Pipe: Both ends closed, freeing pipe.");
        kfree(pipe);
        // node will be freed by vfs_close
    } else {
        spin_unlock(&pipe->lock);
    }
    
    return 0;
}

static vfs_ops_t pipe_ops = {
    .read = pipe_read,
    .write = pipe_write,
    .close = pipe_close,
    .open = NULL,
    .finddir = NULL,
    .readdir = NULL,
    .create = NULL,
    .mkdir = NULL
};

vfs_node_t* pipe_create_node(void) {
    pipe_t* pipe = kmalloc(sizeof(pipe_t));
    memset(pipe, 0, sizeof(pipe_t));
    pipe->readers = 1;
    pipe->writers = 1;
    
    vfs_node_t* node = kmalloc(sizeof(vfs_node_t));
    memset(node, 0, sizeof(vfs_node_t));
    strcpy(node->name, "pipe");
    node->type = VFS_PIPE;
    node->ops = &pipe_ops;
    node->private_data = pipe;
    node->ref_count = 0; // Will be incremented by files
    
    return node;
}

int sys_pipe(int fds[2]) {
    vfs_node_t* node = pipe_create_node();
    if (!node) return -1;
    
    task_t* current = task_get_current();
    
    int fd_read = -1;
    int fd_write = -1;
    
    // Find two free FDs
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (!current->fd_table[i]) {
            if (fd_read == -1) fd_read = i;
            else if (fd_write == -1) {
                fd_write = i;
                break;
            }
        }
    }
    
    if (fd_read == -1 || fd_write == -1) {
        kfree(node->private_data);
        kfree(node);
        return -1;
    }
    
    vfs_file_t* file_read = kmalloc(sizeof(vfs_file_t));
    file_read->node = node;
    file_read->offset = 0;
    file_read->flags = 0; // O_RDONLY
    file_read->ref_count = 1;
    node->ref_count++;
    
    vfs_file_t* file_write = kmalloc(sizeof(vfs_file_t));
    file_write->node = node;
    file_write->offset = 0;
    file_write->flags = 1; // O_WRONLY
    file_write->ref_count = 1;
    node->ref_count++;
    
    current->fd_table[fd_read] = file_read;
    current->fd_table[fd_write] = file_write;
    
    fds[0] = fd_read;
    fds[1] = fd_write;
    
    log_info("Pipe: Created pipe with FDs %d and %d", fd_read, fd_write);
    return 0;
}

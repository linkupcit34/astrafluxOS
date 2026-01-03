#include "vfs.h"
#include "ramfs.h"
#include "../lib/string.h"
#include "../lib/stdio.h"
#include "../mm/heap.h"
#include "../log.h"
#include "../task.h"

vfs_node_t* vfs_root = NULL;

void vfs_init(void) {
    vfs_root = ramfs_create_root();
    log_info("VFS: Root filesystem (RAMFS) initialized");
}

vfs_node_t* vfs_lookup(const char* path) {
    if (!path || *path == '\0') return vfs_root;
    if (strcmp(path, "/") == 0) return vfs_root;

    char path_copy[VFS_MAX_PATH];
    strncpy(path_copy, path, VFS_MAX_PATH);

    vfs_node_t* current = NULL;
    
    if (path[0] == '/') {
        current = vfs_root;
    } else {
        task_t* current_task = task_get_current();
        if (current_task && current_task->cwd[0] != '\0') {
            current = vfs_lookup(current_task->cwd);
        } else {
            current = vfs_root;
        }
    }

    if (!current) return NULL;

    char* saveptr;
    char* token = strtok_r(path_copy, "/", &saveptr);
    while (token != NULL) {
        if (current->type != VFS_DIRECTORY || !current->ops->finddir) {
            if (current != vfs_root) {
                current->ref_count--;
                if (current->ref_count == 0) kfree(current);
            }
            return NULL;
        }

        vfs_node_t* next = current->ops->finddir(current, token);
        if (!next) {
            if (current != vfs_root) {
                current->ref_count--;
                if (current->ref_count == 0) kfree(current);
            }
            return NULL;
        }

        if (current != vfs_root) {
            current->ref_count--;
            if (current->ref_count == 0) kfree(current);
        }

        current = next;
        token = strtok_r(NULL, "/", &saveptr);
    }
    return current;
}

int vfs_create(const char* path) {
    if (!path) return -1;

    // Find parent directory
    char path_copy[VFS_MAX_PATH];
    strncpy(path_copy, path, VFS_MAX_PATH);

    char* last_slash = strrchr(path_copy, '/');
    vfs_node_t* parent = NULL;
    const char* filename = NULL;

    if (!last_slash) {
        // Relative path in current directory
        task_t* current_task = task_get_current();
        if (current_task && current_task->cwd[0] != '\0') {
            parent = vfs_lookup(current_task->cwd);
        } else {
            parent = vfs_root;
        }
        filename = path;
    } else {
        if (last_slash == path_copy) {
            // Parent is root
            parent = vfs_root;
            filename = path + 1;
        } else {
            *last_slash = '\0';
            parent = vfs_lookup(path_copy);
            filename = last_slash + 1;
            // The filename in path_copy might have been modified by vfs_lookup if it used strtok
            // But vfs_lookup makes its own copy, so path_copy is still intact (except for our \0)
        }
    }

    if (!parent) {
        log_error("VFS: Parent directory not found for %s", path);
        return -1;
    }
    
    if (parent->type != VFS_DIRECTORY) {
        log_error("VFS: Parent of %s is not a directory", path);
        if (parent != vfs_root) {
            parent->ref_count--;
            if (parent->ref_count == 0) kfree(parent);
        }
        return -1;
    }

    if (*filename == '\0') {
        log_error("VFS: Filename is empty for %s", path);
        if (parent != vfs_root) {
            parent->ref_count--;
            if (parent->ref_count == 0) kfree(parent);
        }
        return -1;
    }

    if (!parent->ops->create) {
        if (parent != vfs_root) {
            parent->ref_count--;
            if (parent->ref_count == 0) kfree(parent);
        }
        return -1;
    }

    int res = parent->ops->create(parent, filename, 0);

    if (parent != vfs_root) {
        parent->ref_count--;
        if (parent->ref_count == 0) kfree(parent);
    }

    return res;
}

int vfs_mkdir(const char* path) {
    if (!path || path[0] == '\0') return -1;

    // Handle nested directory creation (like mkdir -p)
    char path_copy[VFS_MAX_PATH];
    strncpy(path_copy, path, VFS_MAX_PATH);

    // If it's an absolute path, start from root, otherwise from CWD
    vfs_node_t* current = (path[0] == '/') ? vfs_root : NULL;
    if (!current) {
        task_t* current_task = task_get_current();
        if (current_task && current_task->cwd[0] != '\0') {
            current = vfs_lookup(current_task->cwd);
        } else {
            current = vfs_root;
        }
    }

    char* saveptr;
    char* token = strtok_r(path_copy, "/", &saveptr);
    while (token != NULL) {
        vfs_node_t* next = current->ops->finddir(current, token);
        if (!next) {
            // Directory does not exist, create it
            if (current->ops->mkdir) {
                if (current->ops->mkdir(current, token, 0) < 0) {
                    if (current != vfs_root) {
                        current->ref_count--;
                        if (current->ref_count == 0) kfree(current);
                    }
                    return -1;
                }
                next = current->ops->finddir(current, token);
                if (!next) {
                    if (current != vfs_root) {
                        current->ref_count--;
                        if (current->ref_count == 0) kfree(current);
                    }
                    return -1;
                }
            } else {
                if (current != vfs_root) {
                    current->ref_count--;
                    if (current->ref_count == 0) kfree(current);
                }
                return -1;
            }
        }

        if (next->type != VFS_DIRECTORY) {
            next->ref_count--;
            if (next->ref_count == 0) kfree(next);
            if (current != vfs_root) {
                current->ref_count--;
                if (current->ref_count == 0) kfree(current);
            }
            return -1;
        }

        vfs_node_t* old_current = current;
        current = next;
        if (old_current != vfs_root) {
            old_current->ref_count--;
            if (old_current->ref_count == 0) kfree(old_current);
        }

        token = strtok_r(NULL, "/", &saveptr);
    }

    if (current != vfs_root) {
        current->ref_count--;
        if (current->ref_count == 0) kfree(current);
    }

    return 0;
}

static int get_free_fd(task_t* task) {
    for (int i = 0; i < VFS_MAX_FILES; i++) {
        if (task->fd_table[i] == NULL) return i;
    }
    return -1;
}

int vfs_open(const char* path, uint32_t flags) {
    vfs_node_t* node = vfs_lookup(path);
    if (!node) {
        // Handle creation if flags & O_CREAT? 
        // For now, return error
        return -1;
    }

    if (node->ops->open) {
        if (node->ops->open(node, flags) < 0) return -1;
    }

    task_t* current = task_get_current();
    int fd = get_free_fd(current);
    if (fd == -1) return -1;

    vfs_file_t* file = kmalloc(sizeof(vfs_file_t));
    file->node = node;
    file->offset = 0;
    file->flags = flags;
    file->ref_count = 1;

    current->fd_table[fd] = file;
    return fd;
}

size_t vfs_read(int fd, void* buffer, size_t size) {
    task_t* current = task_get_current();
    if (fd < 0 || fd >= VFS_MAX_FILES || !current->fd_table[fd]) return 0;

    vfs_file_t* file = current->fd_table[fd];
    if (file->node->ops->read) {
        size_t bytes_read = file->node->ops->read(file->node, file->offset, size, (uint8_t*)buffer);
        file->offset += bytes_read;
        return bytes_read;
    }
    return 0;
}

size_t vfs_write(int fd, const void* buffer, size_t size) {
    task_t* current = task_get_current();
    if (fd < 0 || fd >= VFS_MAX_FILES || !current->fd_table[fd]) return 0;

    vfs_file_t* file = current->fd_table[fd];
    if (file->node->ops->write) {
        size_t bytes_written = file->node->ops->write(file->node, file->offset, size, (uint8_t*)buffer);
        file->offset += bytes_written;
        return bytes_written;
    }
    return 0;
}

int vfs_close(int fd) {
    task_t* current = task_get_current();
    if (fd < 0 || fd >= VFS_MAX_FILES || !current->fd_table[fd]) return -1;

    vfs_file_t* file = current->fd_table[fd];
    file->ref_count--;

    if (file->ref_count == 0) {
        if (file->node->ops->close) {
            file->node->ops->close(file);
        }
        
        if (file->node != vfs_root) {
            file->node->ref_count--;
            if (file->node->ref_count == 0) {
                kfree(file->node);
            }
        }
        
        kfree(file);
    }

    current->fd_table[fd] = NULL;
    return 0;
}

int vfs_ioctl(int fd, uint32_t cmd, void* arg) {
    task_t* current = task_get_current();
    if (fd < 0 || fd >= VFS_MAX_FILES || !current->fd_table[fd]) return -1;

    vfs_file_t* file = current->fd_table[fd];
    if (file->node->ops->ioctl) {
        return file->node->ops->ioctl(file->node, cmd, arg);
    }
    return -1;
}

int vfs_stat(const char* path, vfs_stat_t* buf) {
    vfs_node_t* node = vfs_lookup(path);
    if (!node) return -1;

    buf->inode_num = node->inode_num;
    buf->size = node->size;
    buf->type = node->type;

    if (node != vfs_root) {
        node->ref_count--;
        if (node->ref_count == 0) kfree(node);
    }
    return 0;
}

int vfs_readdir(int fd, uint32_t index, vfs_dirent_t* buf) {
    task_t* current = task_get_current();
    if (fd < 0 || fd >= VFS_MAX_FILES || !current->fd_table[fd]) return -1;

    vfs_file_t* file = current->fd_table[fd];
    if (file->node->type != VFS_DIRECTORY || !file->node->ops->readdir) return -1;

    vfs_node_t* entry = file->node->ops->readdir(file->node, index);
    if (!entry) return -1;

    strncpy(buf->name, entry->name, VFS_MAX_PATH);
    buf->inode_num = entry->inode_num;
    buf->type = entry->type;

    // ops->readdir usually returns a newly allocated vnode in this simple VFS
    entry->ref_count--;
    if (entry->ref_count == 0) kfree(entry);

    return 0;
}

int vfs_register_device(const char* name, vfs_ops_t* ops, void* private_data) {
    // Ensure /dev exists
    vfs_mkdir("/dev");

    char path[VFS_MAX_PATH];
    ksprintf(path, "/dev/%s", name);

    if (vfs_create(path) < 0) return -1;

    vfs_node_t* node = vfs_lookup(path);
    if (!node) return -1;

    node->type = VFS_DEVICE;
    node->ops = ops;
    node->private_data = private_data;

    // vfs_lookup increments ref_count, we should keep it for the system registration
    return 0;
}

int vfs_dup2(int oldfd, int newfd) {
    task_t* current = task_get_current();
    if (oldfd < 0 || oldfd >= VFS_MAX_FILES || !current->fd_table[oldfd]) return -1;
    if (newfd < 0 || newfd >= VFS_MAX_FILES) return -1;

    if (oldfd == newfd) return newfd;

    if (current->fd_table[newfd]) {
        vfs_close(newfd);
    }

    current->fd_table[newfd] = current->fd_table[oldfd];
    current->fd_table[newfd]->ref_count++;

    return newfd;
}

int vfs_chdir(const char* path) {
    vfs_node_t* node = vfs_lookup(path);
    if (!node) return -1;

    if (node->type != VFS_DIRECTORY) {
        node->ref_count--;
        if (node->ref_count == 0) kfree(node);
        return -1;
    }

    task_t* current = task_get_current();
    
    // Construct absolute path
    if (path[0] == '/') {
        strncpy(current->cwd, path, VFS_MAX_PATH);
    } else {
        // Simple append for now, should handle .. and .
        size_t len = strlen(current->cwd);
        if (current->cwd[len-1] != '/') {
            strcat(current->cwd, "/");
        }
        strcat(current->cwd, path);
    }

    node->ref_count--;
    if (node->ref_count == 0) kfree(node);
    return 0;
}

#include "vfs.h"
#include "ramfs.h"
#include "lib/string.h"
#include "mm/heap.h"
#include "log.h"

vfs_node_t* vfs_root = NULL;

void vfs_init(void) {
    vfs_root = ramfs_create();
    log_info("VFS: Root filesystem (RAMFS) initialized");
}

static vfs_node_t* vfs_get_node(const char* path) {
    if (!path || path[0] != '/') return NULL;
    if (path[1] == '\0') return vfs_root;

    // Simple path traversal
    vfs_node_t* current = vfs_root;
    char path_copy[VFS_MAX_PATH];
    strncpy(path_copy, path + 1, VFS_MAX_PATH);

    char* token = strtok(path_copy, "/");
    while (token) {
        if (current->ops->finddir) {
            current = current->ops->finddir(current, token);
            if (!current) return NULL;
        } else {
            return NULL;
        }
        token = strtok(NULL, "/");
    }
    return current;
}

vfs_node_t* vfs_open(const char* path, uint32_t flags) {
    vfs_node_t* node = vfs_get_node(path);
    if (node && node->ops->open) {
        node->ops->open(node, flags);
    }
    return node;
}

size_t vfs_read(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer) {
    if (node && node->ops->read) {
        return node->ops->read(node, offset, size, buffer);
    }
    return 0;
}

size_t vfs_write(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer) {
    if (node && node->ops->write) {
        return node->ops->write(node, offset, size, buffer);
    }
    return 0;
}

void vfs_close(vfs_node_t* node) {
    if (node && node->ops->close) {
        node->ops->close(node);
    }
}

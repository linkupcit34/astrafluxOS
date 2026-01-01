#ifndef VFS_H
#define VFS_H

#include <stdint.h>
#include <stddef.h>

#define VFS_MAX_PATH 256
#define VFS_MAX_FILES 128

typedef enum {
    VFS_FILE,
    VFS_DIRECTORY,
    VFS_DEVICE,
    VFS_PIPE
} vfs_node_type_t;

struct vfs_node;

typedef struct {
    int (*open)(struct vfs_node* node, uint32_t flags);
    int (*close)(struct vfs_node* node);
    size_t (*read)(struct vfs_node* node, size_t offset, size_t size, uint8_t* buffer);
    size_t (*write)(struct vfs_node* node, size_t offset, size_t size, uint8_t* buffer);
    struct vfs_node* (*finddir)(struct vfs_node* node, const char* name);
    struct vfs_node* (*readdir)(struct vfs_node* node, uint32_t index);
} vfs_ops_t;

typedef struct vfs_node {
    char name[VFS_MAX_PATH];
    vfs_node_type_t type;
    uint32_t flags;
    uint32_t size;
    uint32_t inode;
    vfs_ops_t* ops;
    void* private_data; // FS specific data
    struct vfs_node* ptr; // For symlinks or mount points
} vfs_node_t;

typedef struct {
    vfs_node_t* node;
    uint32_t offset;
    uint32_t flags;
} vfs_file_t;

/**
 * @brief Initializes the VFS system and mounts the root RAMFS.
 */
void vfs_init(void);

/**
 * @brief Opens a file and returns a vfs_node_t.
 */
vfs_node_t* vfs_open(const char* path, uint32_t flags);

/**
 * @brief Reads from a vfs_node_t.
 */
size_t vfs_read(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer);

/**
 * @brief Writes to a vfs_node_t.
 */
size_t vfs_write(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer);

/**
 * @brief Closes a vfs_node_t.
 */
void vfs_close(vfs_node_t* node);

/**
 * @brief Global root node.
 */
extern vfs_node_t* vfs_root;

#endif

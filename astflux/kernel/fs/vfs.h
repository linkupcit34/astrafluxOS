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

typedef struct {
    uint32_t inode_num;
    size_t size;
    vfs_node_type_t type;
} vfs_stat_t;

typedef struct {
    char name[VFS_MAX_PATH];
    uint32_t inode_num;
    vfs_node_type_t type;
} vfs_dirent_t;

struct vfs_node;

struct vfs_file;

typedef struct {
    int (*open)(struct vfs_node* node, uint32_t flags);
    int (*close)(struct vfs_file* file);
    size_t (*read)(struct vfs_node* node, size_t offset, size_t size, uint8_t* buffer);
    size_t (*write)(struct vfs_node* node, size_t offset, size_t size, uint8_t* buffer);
    int (*ioctl)(struct vfs_node* node, uint32_t cmd, void* arg);
    struct vfs_node* (*finddir)(struct vfs_node* node, const char* name);
    struct vfs_node* (*readdir)(struct vfs_node* node, uint32_t index);
    int (*create)(struct vfs_node* dir, const char* name, uint32_t flags);
    int (*mkdir)(struct vfs_node* dir, const char* name, uint32_t flags);
} vfs_ops_t;

typedef struct vfs_node {
    char name[VFS_MAX_PATH];
    vfs_node_type_t type;
    uint32_t flags;
    size_t size;
    uint32_t inode_num;
    vfs_ops_t* ops;
    struct vfs_filesystem* fs;
    void* private_data; // FS specific data (e.g. ramfs_node_t)
    int ref_count;
} vfs_node_t;

typedef struct vfs_file {
    vfs_node_t* node;
    size_t offset;
    uint32_t flags;
    int ref_count;
} vfs_file_t;

typedef struct vfs_filesystem {
    const char* name;
    vfs_node_t* root;
    // FS-wide operations
    vfs_node_t* (*mount)(struct vfs_filesystem* fs, vfs_node_t* mount_point);
} vfs_filesystem_t;

/**
 * @brief Initializes the VFS system and mounts the root RAMFS.
 */
void vfs_init(void);

/**
 * @brief Opens a file and returns a file descriptor.
 */
int vfs_open(const char* path, uint32_t flags);

/**
 * @brief Reads from a file descriptor.
 */
size_t vfs_read(int fd, void* buffer, size_t size);

/**
 * @brief Writes to a file descriptor.
 */
size_t vfs_write(int fd, const void* buffer, size_t size);

/**
 * @brief Closes a file descriptor.
 */
int vfs_close(int fd);

/**
 * @brief IOCTL for a file descriptor.
 */
int vfs_ioctl(int fd, uint32_t cmd, void* arg);

/**
 * @brief Creates a new file.
 */
int vfs_create(const char* path);

/**
 * @brief Creates a new directory.
 */
int vfs_mkdir(const char* path);

/**
 * @brief Internal: get node from path
 */
vfs_node_t* vfs_lookup(const char* path);

/**
 * @brief Gets file statistics.
 */
int vfs_stat(const char* path, vfs_stat_t* buf);

/**
 * @brief Duplicates a file descriptor.
 */
int vfs_dup2(int oldfd, int newfd);

/**
 * @brief Changes the current working directory.
 */
int vfs_chdir(const char* path);

/**
 * @brief Reads a directory entry.
 */
int vfs_readdir(int fd, uint32_t index, vfs_dirent_t* buf);

/**
 * @brief Global root node.
 */
extern vfs_node_t* vfs_root;

/**
 * @brief Registers a device in /dev.
 */
int vfs_register_device(const char* name, vfs_ops_t* ops, void* private_data);

#endif

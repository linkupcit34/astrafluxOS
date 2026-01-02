#ifndef RAMFS_H
#define RAMFS_H

#include "vfs.h"

/**
 * @brief Creates a new RAMFS root node.
 */
vfs_node_t* ramfs_create_root(void);

#endif

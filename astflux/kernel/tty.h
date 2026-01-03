#ifndef TTY_H
#define TTY_H

#include <stdint.h>
#include <stddef.h>
#include "fs/vfs.h"
#include "task.h"
#include "lib/spinlock.h"

#define TTY_BUFFER_SIZE 1024
#define TTY_LINE_MAX 256

// TTY flags (subset of termios)
#define TTY_ECHO     (1 << 0)
#define TTY_ICANON   (1 << 1) // Canonical mode (line-based)
#define TTY_ISIG     (1 << 2) // Enable signals (Ctrl+C)

// ioctl commands
#define TCGETS      0x5401
#define TCSETS      0x5402

struct termios {
    uint32_t c_iflag;
    uint32_t c_oflag;
    uint32_t c_cflag;
    uint32_t c_lflag;
    uint8_t  c_cc[20];
};

struct tty;

typedef struct tty_ops {
    void (*write)(struct tty* tty, const char* data, size_t size);
    void (*set_config)(struct tty* tty);
} tty_ops_t;

typedef struct tty {
    char name[32];
    uint32_t flags;
    
    // Input buffer (canonical/raw)
    char input_buffer[TTY_BUFFER_SIZE];
    uint32_t input_head;
    uint32_t input_tail;
    uint32_t input_count;
    
    // Line buffer for canonical mode editing
    char line_buffer[TTY_LINE_MAX];
    uint32_t line_pos;
    
    wait_queue_t read_wait;
    spinlock_t lock;
    
    tty_ops_t* ops;
    void* private_data;
    
    // Foreground process group (simplified: just one task for now)
    task_t* foreground_task;
} tty_t;

/**
 * @brief Initializes a TTY structure.
 */
void tty_init(tty_t* tty, tty_ops_t* ops, const char* name);

/**
 * @brief Process an input character (from keyboard/serial).
 */
void tty_input_char(tty_t* tty, char c);

/**
 * @brief IOCTL implementation for TTY.
 */
int tty_ioctl(tty_t* tty, uint32_t cmd, void* arg);

/**
 * @brief VFS open implementation for TTY.
 */
int tty_open(vfs_node_t* node, uint32_t flags);

/**
 * @brief VFS read implementation for TTY.
 */
size_t tty_read(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer);

/**
 * @brief VFS write implementation for TTY.
 */
size_t tty_write(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer);

/**
 * @brief Global TTY for the system console (tty0).
 */
extern tty_t* console_tty;

#endif

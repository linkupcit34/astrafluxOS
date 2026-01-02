#ifndef PTY_H
#define PTY_H

#include "tty.h"

typedef struct pty {
    tty_t master;
    tty_t slave;
} pty_t;

/**
 * @brief Creates a new PTY pair.
 */
pty_t* pty_create(int index);

/**
 * @brief Initializes the PTY system.
 */
void pty_init_system(void);

#endif

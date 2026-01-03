#include "tty.h"
#include "lib/string.h"
#include "lib/spinlock.h"
#include "log.h"
#include "task.h"
#include "signal.h"
#include <stdbool.h>

extern task_t* task_get_current(void);

tty_t* console_tty = NULL;

void tty_init(tty_t* tty, tty_ops_t* ops, const char* name) {
    strncpy(tty->name, name, sizeof(tty->name));
    tty->flags = TTY_ECHO | TTY_ICANON | TTY_ISIG;
    tty->input_head = 0;
    tty->input_tail = 0;
    tty->input_count = 0;
    tty->line_pos = 0;
    tty->ops = ops;
    tty->private_data = NULL;
    tty->foreground_task = NULL;
    tty->read_wait.head = NULL;
    tty->read_wait.tail = NULL;
    tty->lock = 0;
}

static void tty_push_input(tty_t* tty, char c) {
    if (tty->input_count < TTY_BUFFER_SIZE) {
        tty->input_buffer[tty->input_head] = c;
        tty->input_head = (tty->input_head + 1) % TTY_BUFFER_SIZE;
        tty->input_count++;
    }
}

void tty_input_char(tty_t* tty, char c) {
    spin_lock(&tty->lock);

    // Handle signals (Ctrl+C, Ctrl+Z)
    if (tty->flags & TTY_ISIG) {
        if (c == 0x03) { // Ctrl+C -> SIGINT
            if (tty->foreground_task) {
                signal_send(tty->foreground_task->id, SIGINT);
            }
            if (tty->flags & TTY_ECHO) {
                tty->ops->write(tty, "^C\n", 3);
            }
            spin_unlock(&tty->lock);
            return;
        } else if (c == 0x1A) { // Ctrl+Z -> SIGTSTP
            if (tty->foreground_task) {
                signal_send(tty->foreground_task->id, SIGTSTP);
            }
            if (tty->flags & TTY_ECHO) {
                tty->ops->write(tty, "^Z\n", 3);
            }
            spin_unlock(&tty->lock);
            return;
        }
    }

    if (tty->flags & TTY_ICANON) {
        if (c == '\b') { // Backspace
            if (tty->line_pos > 0) {
                tty->line_pos--;
                if (tty->flags & TTY_ECHO) {
                    tty->ops->write(tty, "\b \b", 3);
                }
            }
        } else if (c == '\n' || c == '\r') {
            // Echo newline
            if (tty->flags & TTY_ECHO) {
                tty->ops->write(tty, "\n", 1);
            }
            
            // Push line buffer to input buffer
            for (uint32_t i = 0; i < tty->line_pos; i++) {
                tty_push_input(tty, tty->line_buffer[i]);
            }
            tty_push_input(tty, '\n');
            tty->line_pos = 0;
            
            // Wake up waiting tasks
            task_wakeup(&tty->read_wait);
        } else {
            if (tty->line_pos < TTY_LINE_MAX - 1) {
                tty->line_buffer[tty->line_pos++] = c;
                if (tty->flags & TTY_ECHO) {
                    tty->ops->write(tty, &c, 1);
                }
            }
        }
    } else {
        // Raw mode
        tty_push_input(tty, c);
        if (tty->flags & TTY_ECHO) {
            tty->ops->write(tty, &c, 1);
        }
        // Wake up waiting tasks
        task_wakeup(&tty->read_wait);
    }

    spin_unlock(&tty->lock);
}

int tty_open(vfs_node_t* node, uint32_t flags) {
    tty_t* tty = (tty_t*)node->private_data;
    if (!tty) return -1;

    task_t* current = task_get_current();
    if (current && !current->controlling_tty) {
        current->controlling_tty = tty;
        if (!tty->foreground_task) {
            tty->foreground_task = current;
        }
    }

    return 0;
}

size_t tty_read(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer) {
    tty_t* tty = (tty_t*)node->private_data;
    if (!tty) return 0;

    size_t read = 0;
    
    while (read < size) {
        spin_lock(&tty->lock);
        
        // In canonical mode, we only read if there's at least one newline in the buffer
        // or if the buffer is full.
        bool has_line = false;
        if (tty->flags & TTY_ICANON) {
            for (uint32_t i = 0; i < tty->input_count; i++) {
                uint32_t idx = (tty->input_tail + i) % TTY_BUFFER_SIZE;
                if (tty->input_buffer[idx] == '\n') {
                    has_line = true;
                    break;
                }
            }
        } else {
            has_line = (tty->input_count > 0);
        }

        if (has_line) {
            char c = tty->input_buffer[tty->input_tail];
            tty->input_tail = (tty->input_tail + 1) % TTY_BUFFER_SIZE;
            tty->input_count--;
            spin_unlock(&tty->lock);
            
            buffer[read++] = c;
            if (c == '\n' && (tty->flags & TTY_ICANON)) {
                break; // Return line in canonical mode
            }
        } else {
            spin_unlock(&tty->lock);
            if (read > 0) break; // Return what we have
            
            // Block until data is available
            task_sleep(&tty->read_wait);
        }
    }
    
    return read;
}

size_t tty_write(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer) {
    tty_t* tty = (tty_t*)node->private_data;
    if (!tty || !tty->ops || !tty->ops->write) return 0;

    tty->ops->write(tty, (const char*)buffer, size);
    return size;
}

int tty_ioctl(tty_t* tty, uint32_t cmd, void* arg) {
    if (!tty) return -1;

    switch (cmd) {
        case TCGETS: {
            struct termios* term = (struct termios*)arg;
            term->c_lflag = 0;
            if (tty->flags & TTY_ECHO) term->c_lflag |= TTY_ECHO;
            if (tty->flags & TTY_ICANON) term->c_lflag |= TTY_ICANON;
            if (tty->flags & TTY_ISIG) term->c_lflag |= TTY_ISIG;
            return 0;
        }
        case TCSETS: {
            struct termios* term = (struct termios*)arg;
            spin_lock(&tty->lock);
            tty->flags = 0;
            if (term->c_lflag & TTY_ECHO) tty->flags |= TTY_ECHO;
            if (term->c_lflag & TTY_ICANON) tty->flags |= TTY_ICANON;
            if (term->c_lflag & TTY_ISIG) tty->flags |= TTY_ISIG;
            spin_unlock(&tty->lock);
            return 0;
        }
    }

    return -1;
}

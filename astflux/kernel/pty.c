#include "pty.h"
#include "mm/heap.h"
#include "lib/string.h"
#include "log.h"

static void pty_master_write(tty_t* tty, const char* data, size_t size) {
    pty_t* pty = (pty_t*)tty->private_data;
    for (size_t i = 0; i < size; i++) {
        tty_input_char(&pty->slave, data[i]);
    }
}

static void pty_slave_write(tty_t* tty, const char* data, size_t size) {
    pty_t* pty = (pty_t*)tty->private_data;
    // When slave writes, it goes to master's input
    for (size_t i = 0; i < size; i++) {
        // We push directly to input buffer of master
        // This is a simplified PTY
        if (pty->master.input_count < TTY_BUFFER_SIZE) {
            pty->master.input_buffer[pty->master.input_head] = data[i];
            pty->master.input_head = (pty->master.input_head + 1) % TTY_BUFFER_SIZE;
            pty->master.input_count++;
        }
    }
    task_wakeup(&pty->master.read_wait);
}

static tty_ops_t pty_master_ops = {
    .write = pty_master_write,
    .set_config = NULL
};

static tty_ops_t pty_slave_ops = {
    .write = pty_slave_write,
    .set_config = NULL
};

static vfs_ops_t pty_vfs_ops = {
    .open = tty_open,
    .close = NULL,
    .read = tty_read,
    .write = tty_write
};

pty_t* pty_create(int index) {
    pty_t* pty = kmalloc(sizeof(pty_t));
    
    char master_name[32];
    char slave_name[32];
    ksprintf(master_name, "ptmx%d", index);
    ksprintf(slave_name, "pts/%d", index);

    tty_init(&pty->master, &pty_master_ops, master_name);
    tty_init(&pty->slave, &pty_slave_ops, slave_name);
    
    pty->master.private_data = pty;
    pty->slave.private_data = pty;
    
    // Disable ICANON and ECHO on master by default
    pty->master.flags &= ~(TTY_ICANON | TTY_ECHO);

    vfs_register_device(master_name, &pty_vfs_ops, &pty->master);
    vfs_register_device(slave_name, &pty_vfs_ops, &pty->slave);
    
    log_info("PTY: Created pair %s <-> %s", master_name, slave_name);
    
    return pty;
}

void pty_init_system(void) {
    vfs_mkdir("/dev/pts");
    for (int i = 0; i < 8; i++) {
        pty_create(i);
    }
}

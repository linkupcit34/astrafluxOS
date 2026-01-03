#include "tty.h"
#include "drivers/video/vga.h"
#include "drivers/serial.h"
#include "log.h"
#include "lib/stdio.h"

#define MAX_VTS 4

typedef struct {
    tty_t tty;
    vga_state_t vga_state;
    int index;
} vt_t;

static vt_t vts[MAX_VTS];
static int active_vt = 0;

static void console_write(tty_t* tty, const char* data, size_t size) {
    vt_t* vt = (vt_t*)tty;
    
    for (size_t i = 0; i < size; i++) {
        // Also output to serial for debugging
        serial_putc(data[i]);

        if (vt->index == active_vt) {
            vga_putc(data[i]);
        } else {
            vga_state_putc(&vt->vga_state, data[i]);
        }
    }
}

void console_switch(int index) {
    if (index < 0 || index >= MAX_VTS) return;
    if (index == active_vt) return;

    // Save current state
    vga_state_save(&vts[active_vt].vga_state);

    active_vt = index;
    console_tty = &vts[active_vt].tty;

    // Load new state
    vga_state_load(&vts[active_vt].vga_state);
    
    log_info("Console: Switched to VT%d", index);
}

static tty_ops_t console_ops = {
    .write = console_write,
    .set_config = NULL
};

static int console_ioctl(vfs_node_t* node, uint32_t cmd, void* arg) {
    tty_t* tty = (tty_t*)node->private_data;
    return tty_ioctl(tty, cmd, arg);
}

static vfs_ops_t console_vfs_ops = {
    .open = tty_open,
    .close = NULL,
    .read = tty_read,
    .write = tty_write,
    .ioctl = console_ioctl
};

void console_init(void) {
    for (int i = 0; i < MAX_VTS; i++) {
        char name[8];
        ksprintf(name, "tty%d", i);
        
        tty_init(&vts[i].tty, &console_ops, name);
        vga_state_init(&vts[i].vga_state);
        vts[i].index = i;
        
        vfs_register_device(name, &console_vfs_ops, &vts[i].tty);
    }

    active_vt = 0;
    console_tty = &vts[0].tty;
    
    log_info("Console: %d virtual terminals initialized", MAX_VTS);
}

#include "mouse.h"
#include "../lib/io.h"
#include "../arch/x86_64/idt.h"
#include "../log.h"
#include "../task.h"
#include "../ipc.h"
#include "video/fb.h"

#define MOUSE_DATA_PORT 0x60
#define MOUSE_STATUS_PORT 0x64
#define MOUSE_CMD_PORT 0x64

static int mouse_x = 0;
static int mouse_y = 0;
static int mouse_buttons = 0;

static uint8_t mouse_cycle = 0;
static int8_t mouse_byte[3];

void mouse_wait(uint8_t type) {
    uint32_t timeout = 100000;
    if (type == 0) {
        while (timeout--) {
            if ((inb(MOUSE_STATUS_PORT) & 1) == 1) return;
        }
    } else {
        while (timeout--) {
            if ((inb(MOUSE_STATUS_PORT) & 2) == 0) return;
        }
    }
}

void mouse_write(uint8_t write) {
    mouse_wait(1);
    outb(MOUSE_CMD_PORT, 0xD4);
    mouse_wait(1);
    outb(MOUSE_DATA_PORT, write);
}

uint8_t mouse_read() {
    mouse_wait(0);
    return inb(MOUSE_DATA_PORT);
}

void mouse_callback(interrupt_frame_t* frame) {
    uint8_t status = inb(MOUSE_STATUS_PORT);
    if (!(status & 0x20)) return; // Not from mouse

    mouse_byte[mouse_cycle++] = inb(MOUSE_DATA_PORT);

    if (mouse_cycle == 3) {
        mouse_cycle = 0;

        if (!(mouse_byte[0] & 0x08)) return; // Out of sync

        int dx = mouse_byte[1];
        int dy = mouse_byte[2];

        if (mouse_byte[0] & 0x10) dx -= 256;
        if (mouse_byte[0] & 0x20) dy -= 256;

        mouse_x += dx;
        mouse_y -= dy; // PS/2 y is up, screen y is down

        // Clamp to screen size dynamically
        fb_info_t* fb = fb_get_info();
        if (fb) {
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_x > (int)fb->width - 1) mouse_x = fb->width - 1;
            if (mouse_y > (int)fb->height - 1) mouse_y = fb->height - 1;
        } else {
            // Fallback to safe defaults if FB not initialized
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_x > 1023) mouse_x = 1023;
            if (mouse_y > 767) mouse_y = 767;
        }

        mouse_buttons = mouse_byte[0] & 0x07;

        // Find composer
        task_t* composer = task_get_by_name("composer.elf");
        if (composer) {
            // Send message to composer
            ipc_msg_t msg;
            msg.type = GFX_MSG_MOUSE_EVENT;
            msg.data0 = (uint64_t)mouse_x;
            msg.data1 = (uint64_t)mouse_y;
            msg.data2 = (uint64_t)mouse_buttons;
            
            task_msg_send_kernel(composer->id, &msg);
        }
    }
}

void mouse_init(void) {
    uint8_t status;

    // Enable mouse in PS/2 controller
    mouse_wait(1);
    outb(MOUSE_CMD_PORT, 0xA8);

    // Enable interrupts
    mouse_wait(1);
    outb(MOUSE_CMD_PORT, 0x20);
    mouse_wait(0);
    status = inb(MOUSE_DATA_PORT) | 2;
    mouse_wait(1);
    outb(MOUSE_CMD_PORT, 0x60);
    mouse_wait(1);
    outb(MOUSE_DATA_PORT, status);

    // Default settings
    mouse_write(0xF6);
    mouse_read();

    // Enable data reporting
    mouse_write(0xF4);
    mouse_read();

    // Register IRQ12 -> Vector 44
    idt_register_interrupt_handler(44, mouse_callback);
    log_info("Mouse: Driver initialized");
}

void mouse_get_status(int* x, int* y, int* buttons) {
    *x = mouse_x;
    *y = mouse_y;
    *buttons = mouse_buttons;
}

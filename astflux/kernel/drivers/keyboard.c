#include "keyboard.h"
#include "../arch/x86_64/idt.h"
#include "../lib/io.h"
#include "../log.h"
#include "../tty.h"
#include "../console.h"
#include <stdbool.h>

#define KBD_DATA_PORT 0x60

static bool alt_pressed = false;
static bool ctrl_pressed = false;
static bool shift_pressed = false;

static const char kbd_us[128] = {
    0,  27, '1', '2', '3', '4', '5', '6', '7', '8',	/* 9 */
  '9', '0', '-', '=', '\b',	/* Backspace */
  '\t',			/* Tab */
  'q', 'w', 'e', 'r',	/* 19 */
  't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',	/* Enter key */
    0,			/* 29   - Control */
  'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';',	/* 39 */
 '\'', '`',   0,		/* Left shift */
  '\\', 'z', 'x', 'c', 'v', 'b', 'n',			/* 49 */
  'm', ',', '.', '/',   0,				/* Right shift */
  '*',
    0,	/* Alt */
  ' ',	/* Space bar */
    0,	/* Caps lock */
    0,	/* 59 - F1 key ... > */
    0,   0,   0,   0,   0,   0,   0,   0,
    0,	/* < ... F10 */
    0,	/* 69 - Num lock*/
    0,	/* Scroll Lock */
    0,	/* Home key */
    0,	/* Up Arrow */
    0,	/* Page Up */
  '-',
    0,	/* Left Arrow */
    0,
    0,	/* Right Arrow */
  '+',
    0,	/* 79 - End key*/
    0,	/* Down Arrow */
    0,	/* Page Down */
    0,	/* Insert Key */
    0,	/* Delete Key */
    0,   0,   0,
    0,	/* F11 Key */
    0,	/* F12 Key */
    0,	/* All other keys are undefined */
};

static const char kbd_us_shift[128] = {
    0,  27, '!', '@', '#', '$', '%', '^', '&', '*',	/* 9 */
  '(', ')', '_', '+', '\b',	/* Backspace */
  '\t',			/* Tab */
  'Q', 'W', 'E', 'R',	/* 19 */
  'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n',	/* Enter key */
    0,			/* 29   - Control */
  'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':',	/* 39 */
 '\"', '~',   0,		/* Left shift */
  '|', 'Z', 'X', 'C', 'V', 'B', 'N',			/* 49 */
  'M', '<', '>', '?',   0,				/* Right shift */
  '*',
    0,	/* Alt */
  ' ',	/* Space bar */
};

#define KBD_BUFFER_SIZE 256
static char kbd_buffer[KBD_BUFFER_SIZE];
static int kbd_head = 0;
static int kbd_tail = 0;

#include "../task.h"

#define GFX_MSG_KEY_EVENT 0x1006

static void keyboard_callback(interrupt_frame_t* frame) {
    uint8_t scancode = inb(KBD_DATA_PORT);

    // ... modifiers logic ...
    if (scancode == 0x38) alt_pressed = true;
    else if (scancode == 0xB8) alt_pressed = false;
    else if (scancode == 0x1D) ctrl_pressed = true;
    else if (scancode == 0x9D) ctrl_pressed = false;
    else if (scancode == 0x2A || scancode == 0x36) shift_pressed = true;
    else if (scancode == 0xAA || scancode == 0xB6) shift_pressed = false;

    // Send to composer if it exists
    task_t* composer = task_get_by_name("composer.elf");
    if (composer) {
        ipc_msg_t msg;
        msg.type = GFX_MSG_KEY_EVENT;
        msg.data0 = (uint64_t)scancode;
        msg.data1 = (uint64_t)shift_pressed;
        msg.data2 = (uint64_t)ctrl_pressed;
        msg.data3 = (uint64_t)alt_pressed;
        task_msg_send_kernel(composer->id, &msg);
    }

    // Handle key press (bit 7 is 0)
    if (!(scancode & 0x80)) {
        // Handle VT switching: Alt + F1-F4
        if (alt_pressed && scancode >= 0x3B && scancode <= 0x3E) {
            console_switch(scancode - 0x3B);
            return;
        }

        char c = shift_pressed ? kbd_us_shift[scancode] : kbd_us[scancode];
        
        if (c) {
            // Handle Ctrl shortcuts
            if (ctrl_pressed) {
                if (c >= 'a' && c <= 'z') {
                    c = c - 'a' + 1; // Ctrl+A = 1, Ctrl+B = 2, Ctrl+C = 3, etc.
                } else if (c >= 'A' && c <= 'Z') {
                    c = c - 'A' + 1;
                }
            }

            if (console_tty) {
                tty_input_char(console_tty, c);
            } else {
                // Fallback to internal buffer if TTY not ready
                int next = (kbd_head + 1) % KBD_BUFFER_SIZE;
                if (next != kbd_tail) {
                    kbd_buffer[kbd_head] = c;
                    kbd_head = next;
                }
            }
        }
    }
}

char keyboard_get_char(void) {
    if (kbd_head == kbd_tail) return 0;
    
    char c = kbd_buffer[kbd_tail];
    kbd_tail = (kbd_tail + 1) % KBD_BUFFER_SIZE;
    return c;
}

void keyboard_init(void) {
    // Register IRQ1 -> Vector 33
    idt_register_interrupt_handler(33, keyboard_callback);
    log_info("Keyboard: Driver initialized");
}

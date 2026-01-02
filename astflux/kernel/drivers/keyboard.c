#include "keyboard.h"
#include "arch/x86_64/idt.h"
#include "lib/io.h"
#include "log.h"
#include "tty.h"
#include "console.h"

#define KBD_DATA_PORT 0x60

static bool alt_pressed = false;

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

#define KBD_BUFFER_SIZE 256
static char kbd_buffer[KBD_BUFFER_SIZE];
static int kbd_head = 0;
static int kbd_tail = 0;

static void keyboard_callback(interrupt_frame_t* frame) {
    uint8_t scancode = inb(KBD_DATA_PORT);

    // Track Alt key
    if (scancode == 0x38) { // Alt press
        alt_pressed = true;
        return;
    } else if (scancode == 0xB8) { // Alt release
        alt_pressed = false;
        return;
    }

    // Handle key press (bit 7 is 0)
    if (!(scancode & 0x80)) {
        // Handle VT switching: Alt + F1-F4
        if (alt_pressed && scancode >= 0x3B && scancode <= 0x3E) {
            console_switch(scancode - 0x3B);
            return;
        }

        char c = kbd_us[scancode];
        if (c) {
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

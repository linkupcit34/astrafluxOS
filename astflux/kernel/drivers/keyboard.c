#include "keyboard.h"
#include "arch/x86_64/idt.h"
#include "lib/io.h"
#include "log.h"

#define KBD_DATA_PORT 0x60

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

static void keyboard_callback(interrupt_frame_t* frame) {
    uint8_t scancode = inb(KBD_DATA_PORT);

    // Only handle key press (ignore release for now, bit 7 is set on release)
    if (!(scancode & 0x80)) {
        char c = kbd_us[scancode];
        if (c) {
            log_info("Key pressed: %c (scancode: 0x%x)", c, scancode);
        }
    }
}

void keyboard_init(void) {
    // Register IRQ1 -> Vector 33
    idt_register_interrupt_handler(33, keyboard_callback);
    log_info("Keyboard: Driver initialized");
}

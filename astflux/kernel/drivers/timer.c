#include "timer.h"
#include "arch/x86_64/idt.h"
#include "lib/io.h"
#include "log.h"

static uint64_t ticks = 0;

static void timer_callback(interrupt_frame_t* frame) {
    ticks++;
    if (ticks % 100 == 0) {
        log_debug("Timer tick: %d", ticks);
    }
}

void timer_init(uint32_t frequency) {
    // Register the timer handler (IRQ0 -> Vector 32)
    idt_register_interrupt_handler(32, timer_callback);

    // The value we send to the PIT is the value to divide it's input clock
    // (1193180 Hz) by, to get our required frequency. Important to note is
    // that the divisor must be small enough to fit into 16-bits.
    uint32_t divisor = 1193180 / frequency;

    // Send the command byte.
    outb(0x43, 0x36);

    // Divisor has to be sent byte-wise, so split here into upper/lower bytes.
    uint8_t l = (uint8_t)(divisor & 0xFF);
    uint8_t h = (uint8_t)((divisor >> 8) & 0xFF);

    // Send the frequency divisor.
    outb(0x40, l);
    outb(0x40, h);

    log_info("Timer: PIT initialized at %d Hz", frequency);
}

uint64_t timer_get_ticks(void) {
    return ticks;
}

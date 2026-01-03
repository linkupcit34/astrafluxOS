#include "timer.h"
#include "../arch/x86_64/idt.h"
#include "../lib/io.h"
#include "../log.h"

static uint64_t ticks = 0;
static uint32_t timer_frequency = 0;

static void timer_callback(interrupt_frame_t* frame) {
    ticks++;
    if (ticks % 100 == 0) {
        log_debug("Таймер: тик %d", ticks);
    }
}

void timer_init(uint32_t frequency) {
    idt_register_interrupt_handler(32, timer_callback);

    uint32_t divisor = 1193180 / frequency;

    outb(0x43, 0x36);

    uint8_t l = (uint8_t)(divisor & 0xFF);
    uint8_t h = (uint8_t)((divisor >> 8) & 0xFF);

    outb(0x40, l);
    outb(0x40, h);

    timer_frequency = frequency;

    log_info("Таймер: PIT инициализирован на частоте %d Гц", frequency);
}

uint64_t timer_get_ticks(void) {
    return ticks;
}

uint32_t timer_get_frequency(void) {
    return timer_frequency;
}

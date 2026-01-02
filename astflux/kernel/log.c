#include "log.h"
#include "drivers/video/vga.h"
#include "drivers/serial.h"
#include "lib/stdio.h"
#include "lib/spinlock.h"
#include "lib/io.h"
#include <stdarg.h>

static spinlock_t log_lock = 0;

void log_init(void) {
    vga_init();
    serial_init();
}

static void log_print_prefix(log_level_t level) {
    switch (level) {
        case LOG_LEVEL_INFO:
            vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
            vga_puts("[INFO] ");
            serial_puts("[INFO] ");
            break;
        case LOG_LEVEL_WARN:
            vga_set_color(VGA_COLOR_LIGHT_BROWN, VGA_COLOR_BLACK);
            vga_puts("[WARN] ");
            serial_puts("[WARN] ");
            break;
        case LOG_LEVEL_ERROR:
            vga_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
            vga_puts("[ERROR] ");
            serial_puts("[ERROR] ");
            break;
        case LOG_LEVEL_DEBUG:
            vga_set_color(VGA_COLOR_DARK_GREY, VGA_COLOR_BLACK);
            vga_puts("[DEBUG] ");
            serial_puts("[DEBUG] ");
            break;
    }
    vga_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK);
}

static void log_lock_acquire() {
    // Note: In a real kernel we would save the RFLAGS and restore them
    // For now, we just cli/sti if we are sure we want them enabled.
    // But a better way is to check if they were enabled.
    __asm__ volatile("cli");
    spin_lock(&log_lock);
}

static void log_lock_release() {
    spin_unlock(&log_lock);
    // Only enable if they were supposed to be enabled?
    // For simplicity in this kernel, we only enable after kernel_main is ready.
    // But since log_info is used everywhere, let's just NOT sti() here
    // and let kernel_main handle it.
}

void log_info(const char* fmt, ...) {
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    uint64_t rflags = read_rflags();
    cli();
    spin_lock(&log_lock);
    log_print_prefix(LOG_LEVEL_INFO);
    vga_puts(buf);
    vga_putc('\n');
    serial_puts(buf);
    serial_putc('\n');
    spin_unlock(&log_lock);
    write_rflags(rflags);
}

void log_warn(const char* fmt, ...) {
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    uint64_t rflags = read_rflags();
    cli();
    spin_lock(&log_lock);
    log_print_prefix(LOG_LEVEL_WARN);
    vga_puts(buf);
    vga_putc('\n');
    serial_puts(buf);
    serial_putc('\n');
    spin_unlock(&log_lock);
    write_rflags(rflags);
}

void log_error(const char* fmt, ...) {
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    uint64_t rflags = read_rflags();
    cli();
    spin_lock(&log_lock);
    log_print_prefix(LOG_LEVEL_ERROR);
    vga_puts(buf);
    vga_putc('\n');
    serial_puts(buf);
    serial_putc('\n');
    spin_unlock(&log_lock);
    write_rflags(rflags);
}

void log_debug(const char* fmt, ...) {
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    uint64_t rflags = read_rflags();
    cli();
    spin_lock(&log_lock);
    log_print_prefix(LOG_LEVEL_DEBUG);
    vga_puts(buf);
    vga_putc('\n');
    serial_puts(buf);
    serial_putc('\n');
    spin_unlock(&log_lock);
    write_rflags(rflags);
}

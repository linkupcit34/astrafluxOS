#include "vga.h"
#include "lib/string.h"
#include "lib/io.h"

static uint16_t* const vga_buffer = (uint16_t*)VGA_ADDRESS;
static uint8_t vga_row = 0;
static uint8_t vga_column = 0;
static uint8_t vga_color = 0x0F; // White on Black

static inline uint16_t vga_entry(unsigned char uc, uint8_t color) {
    return (uint16_t)uc | (uint16_t)color << 8;
}

static void vga_update_cursor(void) {
    uint16_t pos = vga_row * VGA_WIDTH + vga_column;
    outb(0x3D4, 0x0F);
    outb(0x3D5, (uint8_t)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (uint8_t)((pos >> 8) & 0xFF));
}

void vga_init(void) {
    vga_clear();
    vga_update_cursor();
}

void vga_set_color(vga_color_t fg, vga_color_t bg) {
    vga_color = fg | bg << 4;
}

void vga_clear(void) {
    for (int y = 0; y < VGA_HEIGHT; y++) {
        for (int x = 0; x < VGA_WIDTH; x++) {
            const int index = y * VGA_WIDTH + x;
            vga_buffer[index] = vga_entry(' ', vga_color);
        }
    }
    vga_row = 0;
    vga_column = 0;
    vga_update_cursor();
}

static void vga_scroll(void) {
    for (int y = 0; y < VGA_HEIGHT - 1; y++) {
        for (int x = 0; x < VGA_WIDTH; x++) {
            vga_buffer[y * VGA_WIDTH + x] = vga_buffer[(y + 1) * VGA_WIDTH + x];
        }
    }
    for (int x = 0; x < VGA_WIDTH; x++) {
        vga_buffer[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = vga_entry(' ', vga_color);
    }
    vga_row = VGA_HEIGHT - 1;
}

void vga_state_init(vga_state_t* state) {
    state->row = 0;
    state->col = 0;
    state->color = 0x0F;
    for (int i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++) {
        state->buffer[i] = vga_entry(' ', state->color);
    }
}

static void vga_state_scroll(vga_state_t* state) {
    for (int y = 0; y < VGA_HEIGHT - 1; y++) {
        for (int x = 0; x < VGA_WIDTH; x++) {
            state->buffer[y * VGA_WIDTH + x] = state->buffer[(y + 1) * VGA_WIDTH + x];
        }
    }
    for (int x = 0; x < VGA_WIDTH; x++) {
        state->buffer[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = vga_entry(' ', state->color);
    }
    state->row = VGA_HEIGHT - 1;
}

void vga_state_putc(vga_state_t* state, char c) {
    if (c == '\n') {
        state->col = 0;
        if (++state->row == VGA_HEIGHT) {
            vga_state_scroll(state);
        }
    } else if (c == '\r') {
        state->col = 0;
    } else if (c == '\b') {
        if (state->col > 0) {
            state->col--;
        } else if (state->row > 0) {
            state->row--;
            state->col = VGA_WIDTH - 1;
        }
        state->buffer[state->row * VGA_WIDTH + state->col] = vga_entry(' ', state->color);
    } else {
        const int index = state->row * VGA_WIDTH + state->col;
        state->buffer[index] = vga_entry(c, state->color);
        if (++state->col == VGA_WIDTH) {
            state->col = 0;
            if (++state->row == VGA_HEIGHT) {
                vga_state_scroll(state);
            }
        }
    }
}

void vga_state_load(const vga_state_t* state) {
    memcpy(vga_buffer, state->buffer, sizeof(state->buffer));
    vga_row = state->row;
    vga_column = state->col;
    vga_color = state->color;
    vga_update_cursor();
}

void vga_state_save(vga_state_t* state) {
    memcpy(state->buffer, vga_buffer, sizeof(state->buffer));
    state->row = vga_row;
    state->col = vga_column;
    state->color = vga_color;
}

void vga_putc(char c) {
    if (c == '\n') {
        vga_column = 0;
        if (++vga_row == VGA_HEIGHT) {
            vga_scroll();
        }
    } else if (c == '\r') {
        vga_column = 0;
    } else if (c == '\b') {
        if (vga_column > 0) {
            vga_column--;
        } else if (vga_row > 0) {
            vga_row--;
            vga_column = VGA_WIDTH - 1;
        }
        vga_buffer[vga_row * VGA_WIDTH + vga_column] = vga_entry(' ', vga_color);
    } else {
        const int index = vga_row * VGA_WIDTH + vga_column;
        vga_buffer[index] = vga_entry(c, vga_color);
        if (++vga_column == VGA_WIDTH) {
            vga_column = 0;
            if (++vga_row == VGA_HEIGHT) {
                vga_scroll();
            }
        }
    }
    vga_update_cursor();
}

void vga_puts(const char* str) {
    for (int i = 0; str[i] != '\0'; i++) {
        vga_putc(str[i]);
    }
}

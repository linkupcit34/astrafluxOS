#define MOUSE_BUFFER_SIZE 16

#include "mouse.h"
#include "../../api/kernel_functions.h"
#include "../../libs/asm.h"
#include "../../libs/device.h"

extern void asm_mouse_handler();

void* mouse_get_position(struct dev_info* device);
unsigned char mouse_get_buttons(struct dev_info* device);
void* mouse_get_buffer(struct dev_info* device);

void* mouse_funcs[] = {
    mouse_get_position,
    mouse_get_buttons,
    mouse_get_buffer
};

signed char MOUSE_X = 160;
signed char MOUSE_Y = 100;
unsigned char MOUSE_BUTTONS = 0;

unsigned char MOUSE_BUFFER[MOUSE_BUFFER_SIZE];
unsigned int MOUSE_BUFFER_PTR = 0;
unsigned char MOUSE_PHASE = 0;
unsigned char MOUSE_BYTES[3];

void mouse_scancode_add_in_buffer(unsigned char byte){
    MOUSE_BUFFER[MOUSE_BUFFER_PTR] = byte;
    MOUSE_BUFFER_PTR = (MOUSE_BUFFER_PTR + 1) % MOUSE_BUFFER_SIZE;
}

void mouse_handler(){
    unsigned char status = inb(0x64);
    if ((status & 0b00000001) == 0b00000001){
        unsigned char data = inb(0x60);
        mouse_scancode_add_in_buffer(data);

        MOUSE_BYTES[MOUSE_PHASE] = data;
        MOUSE_PHASE++;

        if (MOUSE_PHASE == 3){
            MOUSE_PHASE = 0;

            MOUSE_BUTTONS = MOUSE_BYTES[0] & 0b00000111;

            signed char dx = MOUSE_BYTES[1];
            signed char dy = MOUSE_BYTES[2];

            if (MOUSE_BYTES[0] & 0b00010000) dx |= 0xFFFFFF00;
            if (MOUSE_BYTES[0] & 0b00100000) dy |= 0xFFFFFF00;

            MOUSE_X += dx;
            MOUSE_Y -= dy;

            if (MOUSE_X < 0) MOUSE_X = 0;
            if (MOUSE_X > 319) MOUSE_X = 319;
            if (MOUSE_Y < 0) MOUSE_Y = 0;
            if (MOUSE_Y > 199) MOUSE_Y = 199;
        }
    }
    outb(0x20, 0x20);
}

void* mouse_get_position(struct dev_info* device){
    static signed char pos[2];
    pos[0] = MOUSE_X;
    pos[1] = MOUSE_Y;
    return pos;
}

unsigned char mouse_get_buttons(struct dev_info* device){
    return MOUSE_BUTTONS;
}

void* mouse_get_buffer(struct dev_info* device){
    return MOUSE_BUFFER;
}

int mouse_init(struct dev_info* device){
    _intr_disable();

    outb(0x64, 0xA8);
    in_out_wait();

    outb(0x64, 0xD4);
    in_out_wait();
    outb(0x60, 0xF4);
    in_out_wait();

    _pic_update_mask(0, 12, 0);
    _int_reg_handler(44, 0x08, 0x80 | 0x0E, asm_mouse_handler);

    _intr_enable();

    return 1;
}

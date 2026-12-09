#define VIDEO_BUFFER_PTR (0xA0000)
#define GFX_WIDTH 320
#define GFX_HEIGHT 200

#include "gfx.h"
#include "../../libs/device.h"
#include "../../libs/asm.h"

void gfx_set_pixel(struct dev_info* device, unsigned short x, unsigned short y, unsigned char color);
void gfx_draw_line(struct dev_info* device, unsigned short x1, unsigned short y1, unsigned short x2, unsigned short y2, unsigned char color);
void gfx_draw_rect(struct dev_info* device, unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char color);
void gfx_fill_rect(struct dev_info* device, unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char color);
void gfx_clear(struct dev_info* device, unsigned char color);
void gfx_set_mode(struct dev_info* device, unsigned char mode);

void* gfx_funcs[] = {
    gfx_set_pixel,
    gfx_draw_line,
    gfx_draw_rect,
    gfx_fill_rect,
    gfx_clear,
    gfx_set_mode
};

unsigned char GFX_BUFFER[320 * 200];
unsigned char GFX_CURRENT_MODE = 0;

void gfx_set_mode(struct dev_info* device, unsigned char mode){
    if (mode == 0x13){
        outb(0x3C4, 0x04);
        outb(0x3C5, 0x06);
        outb(0x3CE, 0x05);
        outb(0x3CF, 0x02);
        outb(0x3C4, 0x01);
        outb(0x3C5, 0x01);
        outb(0x3D4, 0x12);
        outb(0x3D5, 0xE3);
        outb(0x3D4, 0x14);
        outb(0x3D5, 0x41);
        outb(0x3C0, 0x30);
        outb(0x3C0, 0x41);
        GFX_CURRENT_MODE = 0x13;
    }
}

void gfx_set_pixel(struct dev_info* device, unsigned short x, unsigned short y, unsigned char color){
    if (x >= GFX_WIDTH || y >= GFX_HEIGHT) return;
    unsigned char* video_mem = (unsigned char*)VIDEO_BUFFER_PTR;
    video_mem[y * GFX_WIDTH + x] = color;
    GFX_BUFFER[y * GFX_WIDTH + x] = color;
}

void gfx_draw_line(struct dev_info* device, unsigned short x1, unsigned short y1, unsigned short x2, unsigned short y2, unsigned char color){
    int dx = x2 - x1;
    int dy = y2 - y1;
    int steps = (dx > dy ? dx : dy);
    if (steps < 0) steps = -steps;
    if (steps == 0){
        gfx_set_pixel(device, x1, y1, color);
        return;
    }
    float x_inc = (float)dx / (float)steps;
    float y_inc = (float)dy / (float)steps;
    float x = (float)x1;
    float y = (float)y1;
    for (int i = 0; i <= steps; i++){
        gfx_set_pixel(device, (unsigned short)x, (unsigned short)y, color);
        x += x_inc;
        y += y_inc;
    }
}

void gfx_draw_rect(struct dev_info* device, unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char color){
    gfx_draw_line(device, x, y, x + w - 1, y, color);
    gfx_draw_line(device, x, y + h - 1, x + w - 1, y + h - 1, color);
    gfx_draw_line(device, x, y, x, y + h - 1, color);
    gfx_draw_line(device, x + w - 1, y, x + w - 1, y + h - 1, color);
}

void gfx_fill_rect(struct dev_info* device, unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char color){
    unsigned char* video_mem = (unsigned char*)VIDEO_BUFFER_PTR;
    for (unsigned short yy = y; yy < y + h && yy < GFX_HEIGHT; yy++){
        for (unsigned short xx = x; xx < x + w && xx < GFX_WIDTH; xx++){
            video_mem[yy * GFX_WIDTH + xx] = color;
            GFX_BUFFER[yy * GFX_WIDTH + xx] = color;
        }
    }
}

void gfx_clear(struct dev_info* device, unsigned char color){
    unsigned char* video_mem = (unsigned char*)VIDEO_BUFFER_PTR;
    for (int i = 0; i < GFX_WIDTH * GFX_HEIGHT; i++){
        video_mem[i] = color;
        GFX_BUFFER[i] = color;
    }
}

int gfx_init(struct dev_info* device){
    gfx_set_mode(device, 0x13);
    gfx_clear(device, 0x01);
    return 1;
}

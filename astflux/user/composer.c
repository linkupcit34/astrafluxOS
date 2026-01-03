#include "include/astflux.h"

#define MAX_WINDOWS 32

typedef struct {
    uint32_t id;
    uint32_t owner_pid;
    int x, y, w, h;
    int shmid;
    uint32_t* buffer;
    int active;
} window_t;

window_t windows[MAX_WINDOWS];
int next_win_id = 1;

// Cursor bitmap (8x12)
static uint8_t cursor_mask[12] = {
    0b10000000,
    0b11000000,
    0b11100000,
    0b11110000,
    0b11111000,
    0b11111100,
    0b11111110,
    0b11111111,
    0b11110000,
    0b11011000,
    0b10001100,
    0b00000000
};

void draw_cursor(surface_t* screen, int x, int y) {
    for (int i = 0; i < 12; i++) {
        for (int j = 0; j < 8; j++) {
            if (cursor_mask[i] & (1 << (7 - j))) {
                gfx_draw_pixel(screen, x + j, y + i, 0xFFFFFF); // White
                // Add black border
                if (j == 0 || i == 0 || !(cursor_mask[i] & (1 << (8 - j))) || (i > 0 && !(cursor_mask[i-1] & (1 << (7 - j))))) {
                    // gfx_draw_pixel(screen, x + j, y + i, 0x000000); 
                }
            }
        }
    }
}

int start_menu_open = 0;

void draw_start_menu(surface_t* screen) {
    int menu_w = 200;
    int menu_h = 250;
    int menu_x = 5;
    int menu_y = screen->height - 40 - menu_h;

    // Shadow
    gfx_fill_rect(screen, menu_x + 4, menu_y + 4, menu_w, menu_h, 0x222222);
    // Menu Background
    gfx_fill_rect(screen, menu_x, menu_y, menu_w, menu_h, 0xF0F0F0);
    gfx_draw_rect(screen, menu_x, menu_y, menu_w, menu_h, 0x000000);

    // Menu Title
    gfx_fill_rect(screen, menu_x, menu_y, menu_w, 30, 0x4A90E2);
    gfx_draw_string(screen, menu_x + 10, menu_y + 8, "AstraFlux Menu", 0xFFFFFF);

    // Items
    gfx_draw_string(screen, menu_x + 15, menu_y + 45, "> Explorer", 0x333333);
    gfx_draw_string(screen, menu_x + 15, menu_y + 70, "> Process List", 0x333333);
    gfx_draw_string(screen, menu_x + 15, menu_y + 95, "> System Info", 0x333333);
    gfx_draw_string(screen, menu_x + 15, menu_y + 120, "> Terminal", 0x333333);
    
    gfx_draw_rect(screen, menu_x + 5, menu_y + 210, menu_w - 10, 1, 0xCCCCCC);
    gfx_draw_string(screen, menu_x + 15, menu_y + 220, "Shutdown", 0xCC0000);
}

void draw_desktop_icons(surface_t* screen) {
    // Explorer Icon
    gfx_fill_rect(screen, 20, 20, 50, 50, 0xBDC3C7);
    gfx_draw_rect(screen, 20, 20, 50, 50, 0x000000);
    gfx_draw_string(screen, 15, 75, "Explorer", 0xFFFFFF);

    // Terminal Icon
    gfx_fill_rect(screen, 20, 100, 50, 50, 0x333333);
    gfx_draw_rect(screen, 20, 100, 50, 50, 0x000000);
    gfx_draw_string(screen, 12, 155, "Terminal", 0xFFFFFF);
}

void compose(surface_t* screen, int mx, int my) {
    // 1. Draw background (Darker Sky Blue or Wallpaper pattern)
    gfx_fill_rect(screen, 0, 0, screen->width, screen->height, 0x2C3E50); // Midnight Blue background

    // Draw some simple "wallpaper" patterns
    for (int i = 0; i < (int)screen->width; i += 100) {
        for (int j = 0; j < (int)screen->height; j += 100) {
            gfx_draw_pixel(screen, i, j, 0x34495E);
        }
    }
    
    // Draw AstraFlux OS logo/text on desktop
    gfx_draw_string(screen, screen->width - 250, screen->height - 80, "AstraFlux OS v0.1", 0x7F8C8D);

    // Draw Desktop Icons
    draw_desktop_icons(screen);

    // 2. Draw windows
    for (int i = 0; i < MAX_WINDOWS; i++) {
        if (windows[i].active && windows[i].buffer) {
            // Copy window buffer to screen
            for (int wy = 0; wy < windows[i].h; wy++) {
                int sy = windows[i].y + wy;
                if (sy < 0 || sy >= (int)screen->height) continue;
                
                for (int wx = 0; wx < windows[i].w; wx++) {
                    int sx = windows[i].x + wx;
                    if (sx < 0 || sx >= (int)screen->width) continue;
                    
                    uint32_t color = windows[i].buffer[wy * windows[i].w + wx];
                    screen->buffer[sy * screen->width + sx] = color;
                }
            }
            // Draw window border/titlebar area (simple)
            gfx_draw_rect(screen, windows[i].x - 1, windows[i].y - 26, windows[i].w + 2, windows[i].h + 27, 0x000000);
            gfx_fill_rect(screen, windows[i].x, windows[i].y - 25, windows[i].w, 25, 0x4A90E2);
            
            char title[64];
            snprintf(title, sizeof(title), "Window %u (PID %u)", windows[i].id, windows[i].owner_pid);
            gfx_draw_string(screen, windows[i].x + 5, windows[i].y - 18, title, 0xFFFFFF);

            // Draw Close Button (X)
            gfx_fill_rect(screen, windows[i].x + windows[i].w - 22, windows[i].y - 22, 18, 18, 0xE74C3C); // Red button
            gfx_draw_string(screen, windows[i].x + windows[i].w - 17, windows[i].y - 18, "X", 0xFFFFFF);
        }
    }

    // 3. Draw Taskbar
    gfx_fill_rect(screen, 0, screen->height - 40, screen->width, 40, 0x333333);
    // Start Button
    gfx_fill_rect(screen, 5, screen->height - 35, 80, 30, start_menu_open ? 0x2980B9 : 0x4A90E2);
    gfx_draw_string(screen, 15, screen->height - 28, "START", 0xFFFFFF);
    
    // Draw Clock/Status (Dummy)
    gfx_draw_string(screen, screen->width - 80, screen->height - 28, "12:00", 0xFFFFFF);

    // 4. Draw Start Menu if open
    if (start_menu_open) {
        draw_start_menu(screen);
    }

    // 5. Draw cursor
    draw_cursor(screen, mx, my);
}

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    fb_info_t fb;
    if (fb_get_info(&fb) != 0) {
        printf("Composer: Error getting framebuffer info\n");
        return 1;
    }
    printf("Composer: Screen %dx%d %dbpp at 0x%llx\n", fb.width, fb.height, fb.bpp, fb.address);
    
    surface_t screen;
    screen.buffer = (uint32_t*)fb.address;
    screen.width = fb.width;
    screen.height = fb.height;
    
    int mx = fb.width / 2;
    int my = fb.height / 2;
    int prev_buttons = 0;
    int dragging_win = -1;
    int drag_off_x = 0;
    int drag_off_y = 0;

    for (int i = 0; i < MAX_WINDOWS; i++) windows[i].active = 0;

    compose(&screen, mx, my);

    if (fork() == 0) {
        exec("/bin/explorer.elf", NULL);
        exit(0);
    }
    if (fork() == 0) {
        exec("/bin/flex.elf", NULL);
        exit(0);
    }

    ipc_msg_t msg;
    while(1) {
        if (msg_recv(&msg, 1) == 0) {
            int needs_redraw = 0;

            if (msg.type == GFX_MSG_CREATE_WINDOW) {
                uint32_t w = (uint32_t)msg.data0;
                uint32_t h = (uint32_t)msg.data1;
                
                int slot = -1;
                for (int i = 0; i < MAX_WINDOWS; i++) {
                    if (!windows[i].active) {
                        slot = i;
                        break;
                    }
                }

                if (slot != -1) {
                    size_t size = w * h * 4;
                    int shmid = shmget(0, size, 0);
                    
                    windows[slot].id = next_win_id++;
                    windows[slot].owner_pid = msg.sender_id;
                    windows[slot].x = 100 + (slot * 40);
                    windows[slot].y = 100 + (slot * 40);
                    windows[slot].w = w;
                    windows[slot].h = h;
                    windows[slot].shmid = shmid;
                    windows[slot].buffer = (uint32_t*)shmat(shmid, NULL, 0);
                    windows[slot].active = 1;

                    ipc_msg_t response;
                    response.type = GFX_MSG_WINDOW_CREATED;
                    response.data0 = (uint64_t)shmid;
                    response.data1 = (uint64_t)windows[slot].id;
                    msg_send(msg.sender_id, &response);
                    needs_redraw = 1;
                }
            } 
            else if (msg.type == GFX_MSG_MOUSE_EVENT) {
                int new_mx = (int)msg.data0;
                int new_my = (int)msg.data1;
                int buttons = (int)msg.data2;

                if (buttons & 1) { // Left click
                    if (!(prev_buttons & 1)) {
                        // Check for Start Menu click
                        if (new_mx >= 5 && new_mx < 85 && new_my >= (int)screen.height - 35) {
                            start_menu_open = !start_menu_open;
                            needs_redraw = 1;
                        } else if (new_mx >= 20 && new_mx < 70 && new_my >= 20 && new_my < 70) {
                            // Desktop Icon: Explorer
                            if (fork() == 0) {
                                exec("/bin/explorer.elf", NULL);
                                exit(0);
                            }
                            needs_redraw = 1;
                        } else if (new_mx >= 20 && new_mx < 70 && new_my >= 100 && new_my < 150) {
                            // Desktop Icon: Terminal (using flex)
                            if (fork() == 0) {
                                exec("/bin/flex.elf", NULL);
                                exit(0);
                            }
                            needs_redraw = 1;
                        } else if (start_menu_open && new_mx < 205 && new_my > (int)screen.height - 290) {
                            // Click inside start menu
                            int rel_y = new_my - ((int)screen.height - 40 - 250);
                            if (rel_y >= 40 && rel_y < 65) {
                                // Explorer
                                if (fork() == 0) {
                                    exec("/bin/explorer.elf", NULL);
                                    exit(0);
                                }
                            } else if (rel_y >= 65 && rel_y < 90) {
                                // Process List (using flex for now)
                                if (fork() == 0) {
                                    exec("/bin/ps.elf", NULL);
                                    exit(0);
                                }
                            } else if (rel_y >= 90 && rel_y < 115) {
                                // System Info
                                if (fork() == 0) {
                                    exec("/bin/mem.elf", NULL);
                                    exit(0);
                                }
                            } else if (rel_y >= 210 && rel_y < 240) {
                                // Shutdown (just a placeholder/exit for composer)
                                exit(0);
                            }
                            
                            start_menu_open = 0;
                            needs_redraw = 1;
                        } else {
                            // Check for window clicks (top-down order)
                            for (int i = MAX_WINDOWS - 1; i >= 0; i--) {
                                if (windows[i].active) {
                                    // Check close button
                                    if (new_mx >= windows[i].x + windows[i].w - 22 && new_mx < windows[i].x + windows[i].w - 4 &&
                                        new_my >= (int)windows[i].y - 22 && new_my < (int)windows[i].y - 4) {
                                        // Close window
                                        windows[i].active = 0;
                                        shmdt(windows[i].buffer);
                                        needs_redraw = 1;
                                        break;
                                    }
                                    
                                    // Check titlebar for drag
                                    if (new_mx >= windows[i].x && new_mx < windows[i].x + windows[i].w &&
                                        new_my >= (int)windows[i].y - 25 && new_my < (int)windows[i].y) {
                                        dragging_win = i;
                                        drag_off_x = new_mx - windows[i].x;
                                        drag_off_y = new_my - windows[i].y;
                                        
                                        // Bring to front
                                        window_t tmp = windows[i];
                                        for (int j = i; j < MAX_WINDOWS - 1; j++) windows[j] = windows[j+1];
                                        windows[MAX_WINDOWS - 1] = tmp;
                                        dragging_win = MAX_WINDOWS - 1;
                                        
                                        if (start_menu_open) start_menu_open = 0;
                                        needs_redraw = 1;
                                        break;
                                    }
                                }
                            }
                        }
                    } else if (dragging_win != -1) {
                        // Dragging
                        windows[dragging_win].x = new_mx - drag_off_x;
                        windows[dragging_win].y = new_my - drag_off_y;
                        needs_redraw = 1;
                    }
                } else {
                    dragging_win = -1;
                }

                mx = new_mx;
                my = new_my;
                prev_buttons = buttons;
                needs_redraw = 1;
            }
            else if (msg.type == GFX_MSG_KEY_EVENT) {
                // Forward to active window (top-most)
                for (int i = MAX_WINDOWS - 1; i >= 0; i--) {
                    if (windows[i].active) {
                        msg_send(windows[i].owner_pid, &msg);
                        break;
                    }
                }
            }
            else if (msg.type == GFX_MSG_REDRAW) {
                needs_redraw = 1;
            }

            if (needs_redraw) {
                compose(&screen, mx, my);
            }
        }
    }

    return 0;
}

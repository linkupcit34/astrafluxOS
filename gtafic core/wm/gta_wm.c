// Реализация оконного менеджера

#include "gta_wm.h"
#include "gta_core.h"
#include "../theme/gta_theme.h"
#include "../src/libs/string.h"

struct gta_wm GTA_WM = {
    .compositing = true,
    .shadows = true,
    .animations = true,
    .desktop_icons = true
};

void gta_wm_init(){
    GTA_WM.compositing = true;
    GTA_WM.shadows = true;
    GTA_WM.animations = true;
    GTA_WM.desktop_icons = true;
}

void gta_wm_draw_decorations(){
    // Тени под окнами (простая реализация — затемнённые пиксели)
    if (!GTA_WM.shadows) return;

    for (unsigned int i = 0; i < GTA_WINDOW_COUNT; i++){
        struct gta_window* win = &GTA_WINDOWS[i];
        if (!win->base.visible) continue;
        if (win->win_state == GTA_WIN_CLOSED) continue;

        // Тень справа и снизу от окна
        unsigned char shadow_x = win->base.x + win->base.w;
        unsigned char shadow_y = win->base.y + win->base.h;

        for (int dy = 0; dy < 4; dy++){
            for (int dx = 0; dx < 4; dx++){
                int sx = shadow_x + dx;
                int sy = win->base.y + dy;
                if (sx < 320 && sy < 200){
                    _gfx_set_pixel(sx, sy, 0x00, 0);
                }
            }
        }
        for (int dx = 0; dx < 4; dx++){
            for (int dy = 0; dy < 4; dy++){
                int sx = win->base.x + dx;
                int sy = shadow_y + dy;
                if (sx < 320 && sy < 200){
                    _gfx_set_pixel(sx, sy, 0x00, 0);
                }
            }
        }
    }
}

struct gta_window* gta_wm_create_app_window(unsigned short x, unsigned short y,
                                             unsigned short w, unsigned short h,
                                             unsigned char* title){
    struct gta_window* win = gta_create_window(x, y, w, h, title);
    win->has_title_bar = true;
    win->can_move = true;
    win->can_resize = false;
    win->can_close = true;
    win->title_bar_height = 16;
    win->win_state = GTA_WIN_NORMAL;
    return win;
}

void gta_wm_handle_drag(signed char x, signed char y, bool dragging){
    if (!dragging) return;
    if (GTA_FOCUSED_WINDOW < GTA_WINDOW_COUNT){
        struct gta_window* win = &GTA_WINDOWS[GTA_FOCUSED_WINDOW];
        if (win->can_move && win->win_state == GTA_WIN_NORMAL){
            win->base.x = (unsigned short)x;
            win->base.y = (unsigned short)y;
            if (win->on_move != 0){
                win->on_move(win, win->base.x, win->base.y);
            }
        }
    }
}

void gta_wm_focus(unsigned int id){
    if (id >= GTA_WINDOW_COUNT) return;
    for (unsigned int i = 0; i < GTA_WINDOW_COUNT; i++){
        GTA_WINDOWS[i].base.focused = (GTA_WINDOWS[i].base.id == id);
    }
    GTA_FOCUSED_WINDOW = id;
}



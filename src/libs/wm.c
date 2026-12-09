// Менеджер окон (window manager) — скелет для графической оболочки

#include "wm.h"
#include "gui.h"
#include "string.h"
#include "../api/kernel_functions.h"

struct wm_window WM_WINDOWS[WM_MAX_WINDOWS];
unsigned int WM_WINDOW_COUNT = 0;
unsigned int WM_FOCUSED = 0;

static unsigned char WM_NEXT_Z = 0;

void wm_init(){
    WM_WINDOW_COUNT = 0;
    WM_FOCUSED = 0;
    WM_NEXT_Z = 0;
}

struct wm_window* wm_create_window(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* title){
    if (WM_WINDOW_COUNT >= WM_MAX_WINDOWS) return 0;

    struct wm_window* win = &WM_WINDOWS[WM_WINDOW_COUNT];
    win->base.id = WM_WINDOW_COUNT;
    win->base.visible = true;
    win->base.focused = (WM_WINDOW_COUNT == 0);
    win->base.x = x;
    win->base.y = y;
    win->base.w = w;
    win->base.h = h;
    win->base.title_color = 15;
    win->base.border_color = 7;
    win->base.bg_color = 0x07;

    int i = 0;
    while (title[i] != '\0' && i < 31){
        win->base.title[i] = title[i];
        i++;
    }
    win->base.title[i] = '\0';

    win->state = WIN_STATE_NORMAL;
    win->z_index = WM_NEXT_Z++;
    win->can_move = true;
    win->can_close = true;
    win->on_click = 0;
    win->on_draw = 0;
    win->on_key = 0;

    if (win->base.focused) WM_FOCUSED = win->base.id;

    WM_WINDOW_COUNT++;
    return win;
}

void wm_draw_all(){
    // Сортировка по z-index (пузырьком, простая но работает для малых кол-в)
    for (unsigned int i = 0; i < WM_WINDOW_COUNT; i++){
        for (unsigned int j = i + 1; j < WM_WINDOW_COUNT; j++){
            if (WM_WINDOWS[i].z_index > WM_WINDOWS[j].z_index){
                struct wm_window tmp = WM_WINDOWS[i];
                WM_WINDOWS[i] = WM_WINDOWS[j];
                WM_WINDOWS[j] = tmp;
            }
        }
    }

    // Отрисовываем окна от нижнего к верхнему
    for (unsigned int i = 0; i < WM_WINDOW_COUNT; i++){
        struct wm_window* win = &WM_WINDOWS[i];
        if (!win->base.visible || win->state == WIN_STATE_CLOSED) continue;
        if (win->state == WIN_STATE_MINIMIZED) continue;

        if (win->on_draw != 0){
            win->on_draw(win);
        } else {
            window_draw(&win->base);
        }
    }
}

void wm_focus_window(unsigned int id){
    for (unsigned int i = 0; i < WM_WINDOW_COUNT; i++){
        WM_WINDOWS[i].base.focused = (WM_WINDOWS[i].base.id == id);
    }
    WM_FOCUSED = id;
}

void wm_handle_click(signed char x, signed char y, unsigned char buttons){
    if (!(buttons & 0b00000001)) return;

    // Ищем окно под курсором (сначала верхние)
    for (int i = WM_WINDOW_COUNT - 1; i >= 0; i--){
        struct wm_window* win = &WM_WINDOWS[i];
        if (!win->base.visible) continue;
        if (x >= win->base.x && x < win->base.x + win->base.w &&
            y >= win->base.y && y < win->base.y + win->base.h){
            wm_focus_window(win->base.id);
            if (win->on_click != 0){
                win->on_click(win, x - win->base.x, y - win->base.y);
            }
            return;
        }
    }
}

void wm_handle_mouse_move(signed char x, signed char y){
    // Перетаскивание фокусного окна
    if (WM_FOCUSED < WM_WINDOW_COUNT){
        struct wm_window* win = &WM_WINDOWS[WM_FOCUSED];
        if (win->can_move && win->state == WIN_STATE_NORMAL){
            // Здесь можно добавить логику перетаскивания при зажатой кнопке
        }
    }
}

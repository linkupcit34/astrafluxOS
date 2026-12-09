// Библиотека оконной системы

#include "window.h"
#include "string.h"
#include "../api/kernel_functions.h"

struct window WINDOWS[MAX_WINDOWS];
unsigned int WINDOW_COUNT = 0;
unsigned int FOCUSED_WINDOW_ID = 0;

struct window* window_create(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* title){
    if (WINDOW_COUNT >= MAX_WINDOWS) return 0;

    struct window* win = &WINDOWS[WINDOW_COUNT];
    win->id = WINDOW_COUNT;
    win->visible = true;
    win->focused = (WINDOW_COUNT == 0);
    win->x = x;
    win->y = y;
    win->w = w;
    win->h = h;
    win->title_color = 15;
    win->border_color = 7;
    win->bg_color = 0x07;

    int i = 0;
    while (title[i] != '\0' && i < 31){
        win->title[i] = title[i];
        i++;
    }
    win->title[i] = '\0';

    WINDOW_COUNT++;
    if (win->focused) FOCUSED_WINDOW_ID = win->id;

    return win;
}

void window_draw(struct window* win){
    if (!win->visible) return;

    // Граница окна
    _gfx_fill_rect(win->x, win->y, win->w, win->h, win->border_color, 0);

    // Внутренняя область
    _gfx_fill_rect(win->x + WINDOW_BORDER_WIDTH, win->y + WINDOW_BORDER_WIDTH,
                   win->w - WINDOW_BORDER_WIDTH * 2, win->h - WINDOW_BORDER_WIDTH * 2,
                   win->bg_color, 0);

    // Заголовок окна
    _gfx_fill_rect(win->x + WINDOW_BORDER_WIDTH, win->y + WINDOW_BORDER_WIDTH,
                   win->w - WINDOW_BORDER_WIDTH * 2, WINDOW_TITLE_BAR_HEIGHT,
                   win->focused ? 0x1F : 0x07, 0);

    // Текст заголовка (рисуем посимвольно через sys_print_text будет в программе)
    // Здесь просто枠 заголовка
}

void window_move(struct window* win, unsigned short x, unsigned short y){
    win->x = x;
    win->y = y;
}

void window_close(struct window* win){
    win->visible = false;
    if (win->focused && WINDOW_COUNT > 0){
        FOCUSED_WINDOW_ID = 0;
    }
}

struct window* window_get_by_id(unsigned int id){
    if (id < MAX_WINDOWS && WINDOWS[id].visible){
        return &WINDOWS[id];
    }
    return 0;
}

unsigned int window_get_count(){
    return WINDOW_COUNT;
}

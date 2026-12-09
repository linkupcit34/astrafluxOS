#ifndef INCL_LIB_WM
#define INCL_LIB_WM

#include "window.h"
#include "types.h"

// Состояние окна
enum win_state{
    WIN_STATE_NORMAL = 0,
    WIN_STATE_MINIMIZED = 1,
    WIN_STATE_MAXIMIZED = 2,
    WIN_STATE_CLOSED = 3
};

// Менеджер окон — расширение базовой библиотеки окон
struct wm_window{
    struct window base;
    enum win_state state;
    unsigned char z_index;          // Порядок отрисовки (чем выше — тем поверх)
    bool can_move;                  // Можно ли перетаскивать мышью
    bool can_close;                 // Есть ли кнопка закрытия
    void (*on_click)(struct wm_window* win, signed char x, signed char y);
    void (*on_draw)(struct wm_window* win);
    void (*on_key)(struct wm_window* win, unsigned char scancode);
};

#define WM_MAX_WINDOWS 32

extern struct wm_window WM_WINDOWS[WM_MAX_WINDOWS];
extern unsigned int WM_WINDOW_COUNT;
extern unsigned int WM_FOCUSED;

// Инициализация оконного менеджера
void wm_init();

// Создать окно менеджера
struct wm_window* wm_create_window(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* title);

// Отрисовать все окна менеджера (с учетом z-порядка)
void wm_draw_all();

// Передать фокус окну
void wm_focus_window(unsigned int id);

// Обработать клик мыши в оконном менеджере
void wm_handle_click(signed char x, signed char y, unsigned char buttons);

// Обработать движение мыши (перетаскивание окон)
void wm_handle_mouse_move(signed char x, signed char y);

#endif

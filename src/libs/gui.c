// Библиотека графического интерфейса — центральный рендерер

#include "gui.h"
#include "wm.h"
#include "widget.h"
#include "theme.h"
#include "anim.h"
#include "string.h"
#include "time.h"
#include "../api/kernel_functions.h"

#define TASKBAR_HEIGHT 20

static bool GUI_INITIALIZED = false;
static unsigned int LAST_REDRAW_TICKS = 0;

// Инициализация всей GUI подсистемы
void gui_init(){
    theme_init();
    wm_init();
    widget_init();
    anim_init();
    GUI_INITIALIZED = true;
}

// Отрисовать рабочий стол с учетом текущей темы
void gui_draw_desktop(){
    struct theme* th = theme_get();

    // Заливка фона
    _gfx_fill_rect(0, 0, 320, 200 - TASKBAR_HEIGHT, th->desktop_bg, 0);

    // Сетка на фоне
    for (int y = 0; y < 200 - TASKBAR_HEIGHT; y += 20){
        for (int x = 0; x < 320; x += 20){
            _gfx_set_pixel(x, y, th->desktop_grid, 0);
        }
    }

    // Название системы
    const unsigned char* title = (unsigned char*)"ASTRAFLUX OS";
    // Текст будет выводиться через шрифт (заглушка — цветной прямоугольник)
    _gfx_fill_rect(10, 10, 100, 12, th->window_title_bg, 0);
}

// Отрисовать панель задач
void gui_draw_taskbar(){
    struct theme* th = theme_get();

    _gfx_fill_rect(0, 200 - TASKBAR_HEIGHT, 320, TASKBAR_HEIGHT, th->taskbar_bg, 0);
    _gfx_draw_line(0, 200 - TASKBAR_HEIGHT - 1, 319, 200 - TASKBAR_HEIGHT - 1, th->taskbar_border, 0);

    // Кнопка меню
    _gfx_fill_rect(2, 200 - TASKBAR_HEIGHT + 3, 24, TASKBAR_HEIGHT - 6, th->window_title_bg, 0);
    _gfx_draw_rect(2, 200 - TASKBAR_HEIGHT + 3, 24, TASKBAR_HEIGHT - 6, th->taskbar_border, 0);

    // Индикатор тиков
    unsigned int ticks = _get_ticks(0);
    _gfx_fill_rect(30, 200 - TASKBAR_HEIGHT + 5, 4, 4, th->taskbar_text, 0);
}

// Отрисовать все окна через оконный менеджер
void gui_draw_windows(){
    wm_draw_all();
}

// Отрисовать курсор мыши
void gui_draw_mouse_cursor(){
    struct theme* th = theme_get();

    static signed char old_x = 0;
    static signed char old_y = 0;

    signed char pos[2];
    _mouse_get_position(pos, 0);

    // Затираем старый курсор цветом фона
    _gfx_set_pixel(old_x, old_y, th->desktop_bg, 0);

    // Рисуем новый курсор
    _gfx_set_pixel(pos[0], pos[1], th->cursor_color, 0);
    _gfx_set_pixel(pos[0] + 1, pos[1], th->cursor_color, 0);
    _gfx_set_pixel(pos[0], pos[1] + 1, th->cursor_color, 0);
    _gfx_set_pixel(pos[0] + 1, pos[1] + 1, th->cursor_color, 0);

    old_x = pos[0];
    old_y = pos[1];
}

// Полная перерисовка экрана
void gui_redraw(){
    if (!GUI_INITIALIZED) return;

    gui_draw_desktop();
    gui_draw_taskbar();
    gui_draw_windows();
    widget_draw_all();
    gui_draw_mouse_cursor();
}

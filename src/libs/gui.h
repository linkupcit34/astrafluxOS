#ifndef INCL_LIB_GUI
#define INCL_LIB_GUI

#include "window.h"
#include "types.h"

// Отрисовать рабочий стол
void gui_draw_desktop();

// Отрисовать панель задач
void gui_draw_taskbar();

// Отрисовать все окна
void gui_draw_windows();

// Отрисовать курсор мыши
void gui_draw_mouse_cursor();

// Инициализация GUI
void gui_init();

// Обновить экран (перерисовка всего)
void gui_redraw();

#endif

// Оконный менеджер (Windows-уровень с Ubuntu-декорациями)

#ifndef INCL_GTA_WM
#define INCL_GTA_WM

#include "gta_core.h"

// Оконный менеджер — расширение gta_core
struct gta_wm{
    bool compositing;      // Включена ли отрисовка с эффектами
    bool shadows;          // Тени окон
    bool animations;       // Анимации открытия/закрытия
    bool desktop_icons;    // Иконки на рабочем столе
};

extern struct gta_wm GTA_WM;

// Инициализация оконного менеджера
void gta_wm_init();

// Отрисовать декорации всех окон (тені, скругления, тени)
void gta_wm_draw_decorations();

// Создать стандартное приложение-окно
struct gta_window* gta_wm_create_app_window(unsigned short x, unsigned short y,
                                             unsigned short w, unsigned short h,
                                             unsigned char* title);

// Обработать перетаскивание окна
void gta_wm_handle_drag(signed char x, signed char y, bool dragging);

// Фокус на окно
void gta_wm_focus(unsigned int id);

#endif



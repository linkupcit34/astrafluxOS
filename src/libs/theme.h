#ifndef INCL_LIB_THEME
#define INCL_LIB_THEME

#include "types.h"

// Цветовая тема оболочки
struct theme{
    unsigned char name[32];

    // Цвета окон
    unsigned char window_bg;
    unsigned char window_border;
    unsigned char window_title_bg;
    unsigned char window_title_text;
    unsigned char window_border_active;

    // Цвета виджетов
    unsigned char button_bg;
    unsigned char button_border;
    unsigned char button_text;
    unsigned char button_hover_bg;
    unsigned char button_pressed_bg;

    unsigned char panel_bg;
    unsigned char panel_border;

    // Цвета рабочего стола
    unsigned char desktop_bg;
    unsigned char desktop_grid;

    // Цвета панели задач
    unsigned char taskbar_bg;
    unsigned char taskbar_border;
    unsigned char taskbar_text;

    // Цвет курсора мыши
    unsigned char cursor_color;
};

// Предопределенные темы
extern struct theme THEME_DEFAULT;
extern struct theme THEME_DARK;
extern struct theme THEME_BLUE;
extern struct theme THEME_ASTRAFLUX;

struct theme* g_theme;

// Инициализация темы по умолчанию
void theme_init();

// Применить тему
void theme_apply(struct theme* theme);

// Получить текущую тему
struct theme* theme_get();

#endif

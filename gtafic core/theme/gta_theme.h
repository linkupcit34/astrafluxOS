// Система тем для графической оболочки (Ubuntu-стиль)

#ifndef INCL_GTA_THEME
#define INCL_GTA_THEME

#include "../src/libs/types.h"

struct gta_theme{
    unsigned char name[32];

    // Окна
    unsigned char window_bg;
    unsigned char window_border;
    unsigned char title_bar_bg;
    unsigned char title_bar_text;
    unsigned char title_bar_active_bg;

    // Кнопки
    unsigned char button_bg;
    unsigned char button_border;
    unsigned char button_text;
    unsigned char button_hover_bg;
    unsigned char button_pressed_bg;

    // Панели
    unsigned char panel_bg;
    unsigned char panel_border;

    // Рабочий стол
    unsigned char desktop_bg;
    unsigned char desktop_grid;

    // Панель задач
    unsigned char taskbar_bg;
    unsigned char taskbar_border;
    unsigned char taskbar_text;

    // Курсор
    unsigned char cursor_color;
};

extern struct gta_theme GTA_THEME_UBUNTU;
extern struct gta_theme GTA_THEME_WINDOWS;
extern struct gta_theme GTA_THEME_DARK;
extern struct gta_theme* GTA_CURRENT_THEME;

void gta_theme_init();
void gta_theme_apply(struct gta_theme* theme);
struct gta_theme* gta_theme_get();

#endif



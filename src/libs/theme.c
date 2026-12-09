// Система тем (скинов) для графической оболочки

#include "theme.h"
#include "string.h"

struct theme THEME_DEFAULT = {
    .name = "Default",
    .window_bg = 0x07,
    .window_border = 0x0F,
    .window_title_bg = 0x17,
    .window_title_text = 0x0F,
    .window_border_active = 0x1F,
    .button_bg = 0x17,
    .button_border = 0x0F,
    .button_text = 0x0F,
    .button_hover_bg = 0x27,
    .button_pressed_bg = 0x37,
    .panel_bg = 0x07,
    .panel_border = 0x0F,
    .desktop_bg = 0x01,
    .desktop_grid = 0x02,
    .taskbar_bg = 0x17,
    .taskbar_border = 0x0F,
    .taskbar_text = 0x0F,
    .cursor_color = 0x0F
};

struct theme THEME_DARK = {
    .name = "Dark",
    .window_bg = 0x00,
    .window_border = 0x07,
    .window_title_bg = 0x08,
    .window_title_text = 0x0F,
    .window_border_active = 0x0F,
    .button_bg = 0x08,
    .button_border = 0x07,
    .button_text = 0x0F,
    .button_hover_bg = 0x10,
    .button_pressed_bg = 0x18,
    .panel_bg = 0x00,
    .panel_border = 0x07,
    .desktop_bg = 0x00,
    .desktop_grid = 0x01,
    .taskbar_bg = 0x08,
    .taskbar_border = 0x07,
    .taskbar_text = 0x0F,
    .cursor_color = 0x0F
};

struct theme THEME_BLUE = {
    .name = "Blue",
    .window_bg = 0x09,
    .window_border = 0x1F,
    .window_title_bg = 0x1F,
    .window_title_text = 0x0F,
    .window_border_active = 0x3F,
    .button_bg = 0x1F,
    .button_border = 0x3F,
    .button_text = 0x0F,
    .button_hover_bg = 0x2F,
    .button_pressed_bg = 0x3F,
    .panel_bg = 0x09,
    .panel_border = 0x1F,
    .desktop_bg = 0x09,
    .desktop_grid = 0x1F,
    .taskbar_bg = 0x1F,
    .taskbar_border = 0x3F,
    .taskbar_text = 0x0F,
    .cursor_color = 0x3F
};

struct theme THEME_ASTRAFLUX = {
    .name = "AstraFlux",
    .window_bg = 0x06,
    .window_border = 0x0E,
    .window_title_bg = 0x0E,
    .window_title_text = 0x0F,
    .window_border_active = 0x0C,
    .button_bg = 0x0E,
    .button_border = 0x0C,
    .button_text = 0x0F,
    .button_hover_bg = 0x0C,
    .button_pressed_bg = 0x0A,
    .panel_bg = 0x06,
    .panel_border = 0x0E,
    .desktop_bg = 0x01,
    .desktop_grid = 0x03,
    .taskbar_bg = 0x0E,
    .taskbar_border = 0x0C,
    .taskbar_text = 0x0F,
    .cursor_color = 0x0E
};

struct theme* g_theme = &THEME_DEFAULT;

void theme_init(){
    g_theme = &THEME_ASTRAFLUX; // Тема по умолчанию для AstraFlux OS
}

void theme_apply(struct theme* theme){
    g_theme = theme;
}

struct theme* theme_get(){
    return g_theme;
}

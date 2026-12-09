// Реализация тем оформления (Ubuntu, Windows, Dark)

#include "gta_theme.h"
#include "../src/libs/string.h"

struct gta_theme GTA_THEME_UBUNTU = {
    .name = "Ubuntu",
    .window_bg = 0x07,
    .window_border = 0x0F,
    .title_bar_bg = 0x0E,     // Оранжевый Ubuntu
    .title_bar_text = 0x0F,
    .title_bar_active_bg = 0x0C,
    .button_bg = 0x07,
    .button_border = 0x0F,
    .button_text = 0x0F,
    .button_hover_bg = 0x0E,
    .button_pressed_bg = 0x0C,
    .panel_bg = 0x0E,
    .panel_border = 0x0F,
    .desktop_bg = 0x01,       // Темно-фиолетовый Ubuntu
    .desktop_grid = 0x03,
    .taskbar_bg = 0x0E,
    .taskbar_border = 0x0F,
    .taskbar_text = 0x0F,
    .cursor_color = 0x0F
};

struct gta_theme GTA_THEME_WINDOWS = {
    .name = "Windows",
    .window_bg = 0x07,
    .window_border = 0x0F,
    .title_bar_bg = 0x1F,     // Синий Windows
    .title_bar_text = 0x0F,
    .title_bar_active_bg = 0x1F,
    .button_bg = 0x07,
    .button_border = 0x0F,
    .button_text = 0x0F,
    .button_hover_bg = 0x2F,
    .button_pressed_bg = 0x3F,
    .panel_bg = 0x07,
    .panel_border = 0x0F,
    .desktop_bg = 0x01,
    .desktop_grid = 0x03,
    .taskbar_bg = 0x1F,
    .taskbar_border = 0x0F,
    .taskbar_text = 0x0F,
    .cursor_color = 0x0F
};

struct gta_theme GTA_THEME_DARK = {
    .name = "Dark",
    .window_bg = 0x00,
    .window_border = 0x07,
    .title_bar_bg = 0x08,
    .title_bar_text = 0x0F,
    .title_bar_active_bg = 0x0F,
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

struct gta_theme* GTA_CURRENT_THEME = &GTA_THEME_UBUNTU;

void gta_theme_init(){
    GTA_CURRENT_THEME = &GTA_THEME_UBUNTU; // По умолчанию Ubuntu
}

void gta_theme_apply(struct gta_theme* theme){
    GTA_CURRENT_THEME = theme;
}

struct gta_theme* gta_theme_get(){
    return GTA_CURRENT_THEME;
}



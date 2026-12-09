// Реализация рабочего стола

#include "gta_desktop.h"
#include "../gta_core.h"
#include "../theme/gta_theme.h"
#include "../src/libs/string.h"
#include "../src/libs/time.h"
#include "../src/api/kernel_functions.h"

#define TASKBAR_HEIGHT 24
#define PANEL_BUTTON_SIZE 22

static bool DESKTOP_INITIALIZED = false;
static unsigned int LAST_CLOCK_TICKS = 0;
static bool APP_LAUNCHER_OPEN = false;

void gta_desktop_init(){
    DESKTOP_INITIALIZED = true;
    LAST_CLOCK_TICKS = 0;
    APP_LAUNCHER_OPEN = false;
}

void gta_desktop_draw_wallpaper(){
    struct gta_theme* th = gta_theme_get();

    // Фон рабочего стола (градиент-like через чередование цветов)
    _gfx_fill_rect(0, 0, 320, 200 - TASKBAR_HEIGHT, th->desktop_bg, 0);

    // Сетка на фоне (как в Ubuntu)
    for (int y = 0; y < 200 - TASKBAR_HEIGHT; y += 16){
        for (int x = 0; x < 320; x += 16){
            _gfx_set_pixel(x, y, th->desktop_grid, 0);
        }
    }

    // Название системы в углу
    // "AstraFlux OS" — отрисовано цветными пикселями (заглушка шрифта)
    _gfx_fill_rect(10, 10, 8, 8, th->title_bar_text, 0);
    _gfx_fill_rect(19, 10, 8, 8, th->title_bar_text, 0);
    _gfx_fill_rect(28, 10, 8, 8, th->title_bar_text, 0);
}

void gta_desktop_draw_taskbar(){
    struct gta_theme* th = gta_theme_get();

    // Панель задач внизу экрана
    _gfx_fill_rect(0, 200 - TASKBAR_HEIGHT, 320, TASKBAR_HEIGHT, th->taskbar_bg, 0);
    _gfx_draw_line(0, 200 - TASKBAR_HEIGHT - 1, 319, 200 - TASKBAR_HEIGHT - 1, th->taskbar_border, 0);

    // Кнопка меню (как "Пуск" в Windows / actividades в Ubuntu)
    _gfx_fill_rect(2, 200 - TASKBAR_HEIGHT + 4, PANEL_BUTTON_SIZE, PANEL_BUTTON_SIZE, th->title_bar_bg, 0);
    _gfx_draw_rect(2, 200 - TASKBAR_HEIGHT + 4, PANEL_BUTTON_SIZE, PANEL_BUTTON_SIZE, th->taskbar_border, 0);

    // Индикаторы рабочих столов
    for (int i = 0; i < 4; i++){
        unsigned char ws_color = (i == 0) ? th->taskbar_text : 0x08;
        _gfx_fill_rect(30 + i * 8, 200 - TASKBAR_HEIGHT + 8, 4, 4, ws_color, 0);
    }

    // Часы (заглушка — тики)
    _gfx_fill_rect(280, 200 - TASKBAR_HEIGHT + 6, 4, 4, th->taskbar_text, 0);
}

void gta_desktop_draw_app_launcher(){
    if (!APP_LAUNCHER_OPEN) return;

    struct gta_theme* th = gta_theme_get();

    // Панель приложений (выезжает из кнопки меню)
    _gfx_fill_rect(2, 40, 100, 140, th->panel_bg, 0);
    _gfx_draw_rect(2, 40, 100, 140, th->panel_border, 0);

    // Заголовок меню
    _gfx_fill_rect(4, 42, 96, 12, th->title_bar_bg, 0);

    // Список приложений (заглушки — цветные квадраты)
    const char* apps[] = {"Файлы", "Терминал", "Редактор", "Настройки"};
    int app_y = 60;
    for (int i = 0; i < 4; i++){
        _gfx_fill_rect(8, app_y, 16, 16, th->button_bg, 0);
        _gfx_draw_rect(8, app_y, 16, 16, th->button_border, 0);
        app_y += 24;
    }
}

void gta_desktop_draw_status(){
    // Статусная строка — системная информация
    unsigned int ticks = _get_ticks(0);
    // Мигающий индикатор работы системы
    if ((ticks / 10) % 2 == 0){
        _gfx_fill_rect(312, 200 - TASKBAR_HEIGHT + 8, 4, 4, 0x0A, 0);
    }
}

void gta_desktop_draw_all(){
    if (!DESKTOP_INITIALIZED) return;

    gta_desktop_draw_wallpaper();
    gta_desktop_draw_taskbar();
    gta_desktop_draw_status();

    if (APP_LAUNCHER_OPEN){
        gta_desktop_draw_app_launcher();
    }
}



// Рабочий стол — панель задач, обои, лаунчер приложений (Ubuntu/Windows стиль)

#ifndef INCL_GTA_DESKTOP
#define INCL_GTA_DESKTOP

#include "gta_core.h"

// Инициализация рабочего стола
void gta_desktop_init();

// Отрисовать обои рабочего стола
void gta_desktop_draw_wallpaper();

// Отрисовать панель задач (внизу, как в Windows)
void gta_desktop_draw_taskbar();

// Отрисовать меню "Пуск" / приложения (как в Ubuntu)
void gta_desktop_draw_app_launcher();

// Отрисовать часы и индикаторы
void gta_desktop_draw_status();

// Полная отрисовка рабочего стола
void gta_desktop_draw_all();

#endif



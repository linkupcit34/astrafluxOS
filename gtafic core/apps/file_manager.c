// Реализация демо-файлового менеджера

#include "file_manager.h"
#include "../gta_core.h"
#include "../wm/gta_wm.h"
#include "../theme/gta_theme.h"
#include "../src/libs/string.h"

// Отрисовка содержимого окна файлового менеджера
void fm_draw_content(struct gta_window* win){
    struct gta_theme* th = gta_theme_get();

    // Верхняя панель навигации
    _gfx_fill_rect(win->base.x + 4, win->base.y + 20,
                   win->base.w - 8, 14, th->panel_bg, 0);
    _gfx_draw_rect(win->base.x + 4, win->base.y + 20,
                   win->base.w - 8, 14, th->panel_border, 0);

    // Список файлов (иконки + названия)
    const char* files[] = {"Документы", "Загрузки", "Рабочий стол", "Музыка", "Видео"};
    int fy = win->base.y + 40;
    for (int i = 0; i < 5; i++){
        // Иконка папки (жёлтый квадрат)
        _gfx_fill_rect(win->base.x + 8, fy, 14, 14, 0x0E, 0);
        _gfx_draw_rect(win->base.x + 8, fy, 14, 14, th->button_border, 0);
        fy += 20;
    }
}

// Обработчик нажатия на окно
void fm_on_click(struct gta_window* win, signed char x, signed char y){
    // Заглушка обработчика кликов
}

struct gta_window* gta_fm_win = 0;

void gta_app_filemanager_show(){
    if (gta_fm_win != 0 && gta_fm_win->base.visible) return;

    gta_fm_win = gta_wm_create_app_window(60, 30, 200, 160, (unsigned char*)"Файлы");
    gta_fm_win->on_draw_content = fm_draw_content;
    gta_fm_win->on_move = 0;
}



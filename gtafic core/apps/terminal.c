// Реализация демо-терминала

#include "terminal.h"
#include "../gta_core.h"
#include "../wm/gta_wm.h"
#include "../theme/gta_theme.h"
#include "../src/libs/string.h"

// Отрисовка содержимого терминала
void term_draw_content(struct gta_window* win){
    struct gta_theme* th = gta_theme_get();

    // Чёрная область терминала
    _gfx_fill_rect(win->base.x + 4, win->base.y + 20,
                   win->base.w - 8, win->base.h - 24, 0x00, 0);

    // Приглашение командной строки (заглушка)
    _gfx_fill_rect(win->base.x + 8, win->base.y + 24, 4, 6, th->taskbar_text, 0);
    _gfx_fill_rect(win->base.x + 13, win->base.y + 24, 4, 6, th->taskbar_text, 0);
    _gfx_fill_rect(win->base.x + 18, win->base.y + 24, 4, 6, th->taskbar_text, 0);
    _gfx_fill_rect(win->base.x + 23, win->base.y + 24, 2, 6, th->taskbar_text, 0);
}

// Обработчик клика
void term_on_click(struct gta_window* win, signed char x, signed char y){
    // Фокус ввода в терминал
}

struct gta_window* gta_term_win = 0;

void gta_app_terminal_show(){
    if (gta_term_win != 0 && gta_term_win->base.visible) return;

    gta_term_win = gta_wm_create_app_window(100, 50, 180, 140, (unsigned char*)"Терминал");
    gta_term_win->on_draw_content = term_draw_content;
    gta_term_win->on_move = 0;
}



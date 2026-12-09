// Точка входа графической оболочки — демонстрация всех возможностей

#include "../gta_core.h"
#include "../wm/gta_wm.h"
#include "../desktop/gta_desktop.h"
#include "../apps/file_manager.h"
#include "../apps/terminal.h"
#include "../theme/gta_theme.h"
#include "../src/libs/time.h"
#include "../src/libs/string.h"
#include "../src/api/kernel_functions.h"

// Демонстрационное окно приветствия
void welcome_draw_content(struct gta_window* win){
    struct gta_theme* th = gta_theme_get();

    // Заголовок приветствия
    _gfx_fill_rect(win->base.x + 10, win->base.y + 30, 40, 8, th->title_bar_text, 0);
    _gfx_fill_rect(win->base.x + 52, win->base.y + 30, 40, 8, th->title_bar_text, 0);

    // Описание
    _gfx_fill_rect(win->base.x + 10, win->base.y + 42, 20, 6, th->text_color, 0);
    _gfx_fill_rect(win->base.x + 32, win->base.y + 42, 20, 6, th->text_color, 0);
}

// Обработчик клика по кнопке файлового менеджера
void fm_btn_click(struct gta_widget* w){
    gta_app_filemanager_show();
}

// Обработчик клика по кнопке терминала
void term_btn_click(struct gta_widget* w){
    gta_app_terminal_show();
}

// Главная функция запуска графической оболочки
void gta_shell_main(){
    // Инициализация темы (Ubuntu по умолчанию)
    gta_theme_init();

    // Инициализация ядра GUI
    gta_core_init();

    // Инициализация оконного менеджера
    gta_wm_init();

    // Инициализация рабочего стола
    gta_desktop_init();

    // Создаём окно приветствия
    struct gta_window* welcome = gta_wm_create_app_window(40, 40, 240, 120, (unsigned char*)"AstraFlux OS");
    welcome->on_draw_content = welcome_draw_content;
    welcome->can_close = true;

    // Создаём кнопки запуска приложений на рабочем столе
    struct gta_widget* btn_fm = gta_create_button(10, 150, 60, 20, (unsigned char*)"Файлы");
    btn_fm->on_click = fm_btn_click;

    struct gta_widget* btn_term = gta_create_button(80, 150, 60, 20, (unsigned char*)"Терминал");
    btn_term->on_click = term_btn_click;

    // Главный цикл оболочки
    while (1){
        unsigned int ticks = _get_ticks(0);
        static unsigned int last_ticks = 0;

        // Обновляем анимации
        // (здесь будет вызов gta_anim_update_all())

        // Перерисовка каждые несколько тиков
        if (ticks - last_ticks >= 3){
            last_ticks = ticks;

            // Отрисовываем рабочий стол
            gta_desktop_draw_all();

            // Отрисовываем все окна
            gta_draw_all();

            // Отрисовываем виджеты (кнопки запуска)
            for (unsigned int i = 0; i < GTA_WIDGET_COUNT; i++){
                struct gta_widget* w = &GTA_WIDGETS[i];
                if (!w->visible) continue;
                if (w->on_draw != 0){
                    w->on_draw(w);
                } else {
                    switch (w->type){
                        case GTA_WIDGET_BUTTON:
                            // Отрисовка кнопки с учётом темы
                            unsigned char bg = w->bg_color;
                            if (w->state == GTA_WIDGET_HOVERED) bg = 0x0E;
                            if (w->state == GTA_WIDGET_PRESSED) bg = 0x0C;
                            _gfx_fill_rect(w->x, w->y, w->w, w->h, bg, 0);
                            _gfx_draw_rect(w->x, w->y, w->w, w->h, w->border_color, 0);
                            break;
                        default: break;
                    }
                }
            }

            // Курсор мыши
            signed char pos[2];
            _mouse_get_position(pos, 0);
            static signed char old_x = 0, old_y = 0;
            _gfx_set_pixel(old_x, old_y, 0x01, 0); // затираем старый
            _gfx_set_pixel(pos[0], pos[1], 0x0F, 0); // рисуем новый
            _gfx_set_pixel(pos[0] + 1, pos[1], 0x0F, 0);
            _gfx_set_pixel(pos[0], pos[1] + 1, 0x0F, 0);
            old_x = pos[0];
            old_y = pos[1];
        }

        // Обработка мыши
        unsigned char buttons = _mouse_get_buttons(0);
        _mouse_get_position(pos, 0);

        static unsigned char last_buttons = 0;
        if ((buttons & 0b00000001) && !(last_buttons & 0b00000001)){
            gta_handle_click(pos[0], pos[1], buttons);
        }

        if (pos[0] != old_x || pos[1] != old_y){
            gta_handle_mouse_move(pos[0], pos[1]);
        }

        last_buttons = buttons;
    }
}



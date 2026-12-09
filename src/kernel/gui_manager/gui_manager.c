// Менеджер графического интерфейса ядра

#include "gui_manager.h"
#include "../device_manager/device_manager.h"
#include "../driver_manager/driver_manager.h"
#include "../../libs/wm.h"
#include "../../libs/widget.h"
#include "../../libs/anim.h"
#include "../../libs/theme.h"
#include "../../libs/string.h"

extern unsigned int EXECUTE_PROGRAM;

static bool GUI_INITIALIZED = false;
static unsigned int LAST_TICKS = 0;

static signed char LAST_MOUSE_X = 0;
static signed char LAST_MOUSE_Y = 0;
static unsigned char LAST_MOUSE_BUTTONS = 0;

void gui_manager_init(){
    gui_init();
    GUI_INITIALIZED = true;

    // Создаем示тельное окно терминала
    struct wm_window* term_win = wm_create_window(50, 40, 220, 140, (unsigned char*)"Терминал");
    term_win->on_draw = 0;

    // Создаем кнопку на рабочем столе
    struct widget* btn = widget_button(10, 182, 60, 16, (unsigned char*)"Меню");
    btn->on_click = 0;
}

void gui_manager_handle_mouse_click(signed char x, signed char y, unsigned char buttons){
    if (!(buttons & 0b00000001)) return;

    // Клик по панели задач
    if (y >= 180){
        if (x >= 2 && x <= 26){
            // Кнопка меню
            return;
        }
    }

    // Клик по окнам и виджетам
    wm_handle_click(x, y, buttons);
    widget_handle_click(x, y);
}

void gui_manager_launch_program(unsigned int program_index){
    EXECUTE_PROGRAM = 1;
}

void gui_manager_loop(){
    if (!GUI_INITIALIZED) return;

    unsigned int current_ticks = _get_ticks(0);

    // Обновляем анимации
    anim_update_all();

    // Перерисовка каждые несколько тиков
    if (current_ticks - LAST_TICKS >= 5){
        LAST_TICKS = current_ticks;
        gui_redraw();
    }

    // Обработка мыши
    unsigned char buttons = _mouse_get_buttons(0);
    signed char pos[2];
    _mouse_get_position(pos, 0);

    // Обработка клика
    if ((buttons & 0b00000001) && !(LAST_MOUSE_BUTTONS & 0b00000001)){
        gui_manager_handle_mouse_click(pos[0], pos[1], buttons);
    }

    // Обработка наведения
    if (pos[0] != LAST_MOUSE_X || pos[1] != LAST_MOUSE_Y){
        widget_handle_hover(pos[0], pos[1]);
        wm_handle_mouse_move(pos[0], pos[1]);
    }

    LAST_MOUSE_X = pos[0];
    LAST_MOUSE_Y = pos[1];
    LAST_MOUSE_BUTTONS = buttons;
}

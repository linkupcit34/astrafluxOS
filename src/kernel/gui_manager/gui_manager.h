#ifndef INCL_KERNEL_GUI_MANAGER
#define INCL_KERNEL_GUI_MANAGER

#include "../../libs/window.h"
#include "../../libs/gui.h"

// Инициализация GUI менеджера
void gui_manager_init();

// Главный цикл событий GUI (вызывается из kernel_loop)
void gui_manager_loop();

// Обработка клика мыши
void gui_manager_handle_mouse_click(signed char x, signed char y, unsigned char buttons);

// Запуск программы по клику на иконку рабочего стола
void gui_manager_launch_program(unsigned int program_index);

#endif

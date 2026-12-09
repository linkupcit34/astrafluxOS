// GRUB header
__attribute__((section(".multiboot")))
const unsigned int multiboot_header[] = {
	0x1BADB002,
	0,
	-(0x1BADB002)
};

// Kernel
#include "gdt.h"
#include "IDT_PIC.h"

// api
#include "../api/api.h"
#include "../api/kernel_functions.h"

// libs
#include "../libs/asm.h"
#include "../libs/io.h"
#include "../libs/device.h"
#include "../libs/time.h"
#include "../libs/string.h"

// gui
#include "../libs/window.h"
#include "../libs/gui.h"
#include "gui_manager/gui_manager.h"

unsigned int EXECUTE_PROGRAM = 0;

// Loop
__attribute__((section(".kernel_loop"))) void kernel_loop(void) {
    while(1)
    {
        if (EXECUTE_PROGRAM == 0){
            gui_manager_loop();
        }

        else{

            EXECUTE_PROGRAM = 0;
        }
        time_sleep(10);
    }
}

void logo(){
    time_sleep(500);
    kclear();
    const int delay = 50;
    const int text_delay = 25;
    kprintc("\n", 15, 0);
    kprintc("@@@@@@                \n", 15, 0);time_sleep(delay);
    kprintc("@@@@@@                \n", 15, 0);time_sleep(delay);
    kprintc("@@@@@@   @@@@@@@      \n", 15, 0);time_sleep(delay);
    kprintc("@@@@@@ @@@@@@@        \n", 15, 0);time_sleep(delay);
    kprintc("@@@@@@@@@@@@          \n", 15, 0);time_sleep(delay);
    kprintc("@@@@@@@@@@@           \n", 15, 0);time_sleep(delay);
    kprintc("@@@@@@@@@@@@          \n", 15, 0);time_sleep(delay);
    kprintc("@@@@@@@@@@@@@@        \n", 15, 0);time_sleep(delay);
    kprintc("@@@@@@  @@@@@@@       \n", 15, 0);time_sleep(delay);
    kprintc("@@@@@@    @@@@@@@     \n", 11, 0);time_sleep(delay);
    kprintc("@@@@@@      @@@@@@@   \n", 11, 0);time_sleep(delay);
    kprintc("@@@@@@        @@@@@@@ \n", 1, 0);time_sleep(delay);
    kprintc("\n", 15, 0);time_sleep(delay);

    kprintcp("@@@@@@@@@@@@             @      ", 0, 5, 15, 0, 0);
    kprintcp("@@@@@@@@@@@            @@@@@    ", 0, 6, 15, 0, 0);
    kprintcp("@@@@@@@@@@@@             @      ", 0, 7, 15, 0, 0);
    time_sleep(text_delay);
    kprintcp("@@@@@@@@@@@@            @      ", 0, 5, 15, 0, 0);
    kprintcp("@@@@@@@@@@@           @@@@@    ", 0, 6, 15, 0, 0);
    kprintcp("@@@@@@@@@@@@            @      ", 0, 7, 15, 0, 0);
    time_sleep(text_delay);
    kprintcp("@@@@@@@@@@@@           @      ", 0, 5, 15, 0, 0);
    kprintcp("@@@@@@@@@@@          @@@@@    ", 0, 6, 15, 0, 0);
    kprintcp("@@@@@@@@@@@@           @      ", 0, 7, 15, 0, 0);
    time_sleep(text_delay);
    kprintcp("@@@@@@@@@@@@          @      ", 0, 5, 15, 0, 0);
    kprintcp("@@@@@@@@@@@         @@@@@    ", 0, 6, 15, 0, 0);
    kprintcp("@@@@@@@@@@@@          @      ", 0, 7, 15, 0, 0);
    time_sleep(text_delay);
    kprintcp("@@@@@@@@@@@@         @      ", 0, 5, 15, 0, 0);
    kprintcp("@@@@@@@@@@@        @@@@@    ", 0, 6, 15, 0, 0);
    kprintcp("@@@@@@@@@@@@         @      ", 0, 7, 15, 0, 0);
    time_sleep(text_delay);
    kprintcp("@@@@@@@@@@@@        @      ", 0, 5, 15, 0, 0);
    kprintcp("@@@@@@@@@@@       @@@@@    ", 0, 6, 15, 0, 0);
    kprintcp("@@@@@@@@@@@@        @      ", 0, 7, 15, 0, 0);
    time_sleep(text_delay);
    kprintcp("@@@@@@@@@@@@       @      ", 0, 5, 15, 0, 0);
    kprintcp("@@@@@@@@@@@      @@@@@    ", 0, 6, 15, 0, 0);
    kprintcp("@@@@@@@@@@@@       @      ", 0, 7, 15, 0, 0);
    time_sleep(text_delay);
    kprintcp("@@@@@@@@@@@@      @      ", 0, 5, 15, 0, 0);
    kprintcp("@@@@@@@@@@@     @@@@@    ", 0, 6, 15, 0, 0);
    kprintcp("@@@@@@@@@@@@      @      ", 0, 7, 15, 0, 0);
    time_sleep(text_delay);
    kprintcp("@@@@@@@@@@@@     @      ", 0, 5, 15, 0, 0);
    kprintcp("@@@@@@@@@@@    @@@@@    ", 0, 6, 15, 0, 0);
    kprintcp("@@@@@@@@@@@@     @      ", 0, 7, 15, 0, 0);
    time_sleep(text_delay);
    kprintcp("@@@@@@@@@@@@    @      ", 0, 5, 15, 0, 0);
    kprintcp("@@@@@@@@@@@   @@@@@    ", 0, 6, 15, 0, 0);
    kprintcp("@@@@@@@@@@@@    @      ", 0, 7, 15, 0, 0);
    time_sleep(text_delay);
    kprintcp("@@@@@@@@@@@@   @      ", 0, 5, 15, 0, 0);
    kprintcp("@@@@@@@@@@@  @@@@@    ", 0, 6, 15, 0, 0);
    kprintcp("@@@@@@@@@@@@   @      ", 0, 7, 15, 0, 0);
    time_sleep(text_delay);

    kprintcp("\n", 0, 13, 15, 0, 1);
    kprintc("A ", 15, 0);
    time_sleep(delay);
    kprintc("S ", 15, 0);
    time_sleep(delay);
    kprintc("T ", 15, 0);
    time_sleep(delay);
    kprintc("R ", 15, 0);
    time_sleep(delay);
    kprintc("A ", 15, 0);
    time_sleep(delay);
    kprintc("F ", 15, 0);
    time_sleep(delay);
    kprintc("L ", 15, 0);
    time_sleep(delay);
    kprintc("U ", 15, 0);
    time_sleep(delay);
    kprintc("X ", 15, 0);
    time_sleep(delay);
    kprintc("O ", 15, 0);
    time_sleep(delay);
    kprintc("S", 15, 0);
}

void test(){
    // Тест графического режима — рисуем приветствие
    struct dev_info* gfx = devman_get_first_device_by_specs(DEV_TYPE_VIRT, DEV_UNKNOW, VIRT_DISPLAY_CONTROLLER, VIRT_DISPLAY_VGA);
    if (gfx != 0 && gfx->driver != 0){
        _gfx_fill_rect(80, 80, 160, 40, 0x0F, 0);
        _gfx_draw_rect(80, 80, 160, 40, 0x0F, 0);
    }
}

// Main
void kmain(void){

	// GDT table init
	gdt_init();

	// Remap interrupts
	PIC_remap();

	// Init API
	api_init();

	// Find devices and drivers
	devman_find_devices();

	// Init GUI
	gui_manager_init();

	// log
	kput("Device Manager: ");
	kprinti(devman_get_device_count());
	kput(" devices detected.\n");

	int found_drivers = 0;
	struct dev_info* devs = devman_get_devices();
	for (int i = 0; i < devman_get_device_count(); i++){
		if (devs[i].driver != 0)
			found_drivers++;
	}

	kput("Driver Manager: ");
	kprinti(found_drivers);
	kput(" drivers successfully attached.\n");

    // Создаем тестовое окно
    struct window* test_win = window_create(50, 40, 200, 120, (unsigned char*)"Терминал");

    // Переключаемся в графический режим
    struct dev_info* gfx_dev = devman_get_first_device_by_specs(DEV_TYPE_VIRT, DEV_UNKNOW, VIRT_DISPLAY_CONTROLLER, VIRT_DISPLAY_VGA);
    if (gfx_dev != 0 && gfx_dev->driver != 0){
        _gfx_set_mode(0x13, gfx_dev->id);
        _gfx_clear(0x01, gfx_dev->id);
    }

    // Отрисовываем рабочий стол
    gui_redraw();

	logo();

    test();

	// Endless loop
	kernel_loop();
}

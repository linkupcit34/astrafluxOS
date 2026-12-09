// Графическая оболочка уровня Windows, вдохновленная Ubuntu
// Папка: gtafic core

#ifndef INCL_GTA_GFX_CORE
#define INCL_GTA_GFX_CORE

#include "../src/libs/types.h"

// Разрешение экрана по умолчанию (VGA режим 0x13)
#define GTA_SCREEN_WIDTH  320
#define GTA_SCREEN_HEIGHT 200

// Цвета темы по умолчанию (Ubuntu-стиль: оранжево-фиолетовый)
#define GTA_COLOR_ORANGE     0x0E  // Оранжевый Ubuntu
#define GTA_COLOR_PURPLE     0x0D  // Фиолетовый Ubuntu
#define GTA_COLOR_WHITE      0x0F
#define GTA_COLOR_GRAY       0x07
#define GTA_COLOR_DARK_GRAY  0x08
#define GTA_COLOR_BLACK      0x00

// Состояния окна
enum gta_win_state{
    GTA_WIN_NORMAL   = 0,
    GTA_WIN_MAXIMIZED = 1,
    GTA_WIN_MINIMIZED = 2,
    GTA_WIN_CLOSED   = 3
};

// Типы виджетов
enum gta_widget_type{
    GTA_WIDGET_WINDOW    = 0,
    GTA_WIDGET_BUTTON    = 1,
    GTA_WIDGET_LABEL     = 2,
    GTA_WIDGET_PANEL     = 3,
    GTA_WIDGET_MENU_BAR  = 4,
    GTA_WIDGET_MENU_ITEM = 5,
    GTA_WIDGET_CHECKBOX  = 6,
    GTA_WIDGET_TEXTBOX   = 7
};

// Состояние виджета
enum gta_widget_state{
    GTA_WIDGET_NORMAL    = 0,
    GTA_WIDGET_HOVERED   = 1,
    GTA_WIDGET_PRESSED   = 2,
    GTA_WIDGET_DISABLED  = 3
};

// Базовая структура виджета
struct gta_widget{
    unsigned int id;
    enum gta_widget_type type;
    enum gta_widget_state state;
    bool visible;
    bool enabled;
    unsigned short x;
    unsigned short y;
    unsigned short w;
    unsigned short h;
    unsigned char bg_color;
    unsigned char border_color;
    unsigned char text_color;
    unsigned char title[64];
    void (*on_click)(struct gta_widget* w);
    void (*on_draw)(struct gta_widget* w);
    void (*on_hover)(struct gta_widget* w);
};

// Окно (расширение виджета)
struct gta_window{
    struct gta_widget base;
    enum gta_win_state win_state;
    unsigned char z_index;
    bool has_title_bar;
    bool can_move;
    bool can_resize;
    bool can_close;
    unsigned char title_bar_height;
    void (*on_close)(struct gta_window* win);
    void (*on_move)(struct gta_window* win, unsigned short x, unsigned short y);
    void (*on_draw_content)(struct gta_window* win);
};

#define GTA_MAX_WINDOWS  32
#define GTA_MAX_WIDGETS  128
#define GTA_TITLE_BAR_HEIGHT 16

// Глобальные массивы
extern struct gta_window GTA_WINDOWS[GTA_MAX_WINDOWS];
extern unsigned int GTA_WINDOW_COUNT;
extern struct gta_widget GTA_WIDGETS[GTA_MAX_WIDGETS];
extern unsigned int GTA_WIDGET_COUNT;
extern unsigned int GTA_FOCUSED_WINDOW;

// Инициализация графического ядра
void gta_core_init();

// Создать окно
struct gta_window* gta_create_window(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* title);

// Создать кнопку
struct gta_widget* gta_create_button(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* text);

// Создать метку
struct gta_widget* gta_create_label(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* text);

// Создать панель
struct gta_widget* gta_create_panel(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char bg_color);

// Отрисовать всё
void gta_draw_all();

// Обработать клик мыши
void gta_handle_click(signed char x, signed char y, unsigned char buttons);

// Обработать движение мыши
void gta_handle_mouse_move(signed char x, signed char y);

// Перерисовка экрана
void gta_redraw();

#endif



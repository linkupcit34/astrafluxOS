#ifndef INCL_LIB_WIDGET
#define INCL_LIB_WIDGET

#include "types.h"

// Типы виджетов
enum widget_type{
    WIDGET_BUTTON = 0,
    WIDGET_LABEL = 1,
    WIDGET_PANEL = 2,
    WIDGET_CHECKBOX = 3,
    WIDGET_TEXTBOX = 4
};

// Состояние виджета
enum widget_state{
    WIDGET_STATE_NORMAL = 0,
    WIDGET_STATE_HOVERED = 1,
    WIDGET_STATE_PRESSED = 2,
    WIDGET_STATE_DISABLED = 3
};

// Базовый виджет
struct widget{
    unsigned int id;
    enum widget_type type;
    enum widget_state state;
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
    void (*on_click)(struct widget* w);
    void (*on_draw)(struct widget* w);
    void (*on_hover)(struct widget* w);
};

#define MAX_WIDGETS 64

extern struct widget WIDGETS[MAX_WIDGETS];
extern unsigned int WIDGET_COUNT;

// Инициализация системы виджетов
void widget_init();

// Создать кнопку
struct widget* widget_button(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* text);

// Создать метку (label)
struct widget* widget_label(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* text);

// Создать панель
struct widget* widget_panel(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char bg_color);

// Отрисовать все виджеты
void widget_draw_all();

// Обработать клик по виджетам
void widget_handle_click(signed char x, signed char y);

// Обработать наведение мыши
void widget_handle_hover(signed char x, signed char y);

#endif

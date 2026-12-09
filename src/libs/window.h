#ifndef INCL_LIB_WINDOW
#define INCL_LIB_WINDOW

#define MAX_WINDOWS 16
#define WINDOW_TITLE_BAR_HEIGHT 14
#define WINDOW_BORDER_WIDTH 2

#include "types.h"

// Глобальные массивы окон (определены в window.c)
extern struct window WINDOWS[MAX_WINDOWS];
extern unsigned int WINDOW_COUNT;
extern unsigned int FOCUSED_WINDOW_ID;

// Структура окна
struct window{
    unsigned int id;
    bool visible;
    bool focused;
    unsigned short x;
    unsigned short y;
    unsigned short w;
    unsigned short h;
    unsigned char title[32];
    unsigned char* buffer;
    unsigned char title_color;
    unsigned char border_color;
    unsigned char bg_color;
};

// Создать окно
struct window* window_create(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* title);

// Нарисовать окно
void window_draw(struct window* win);

// Переместить окно
void window_move(struct window* win, unsigned short x, unsigned short y);

// Закрыть окно
void window_close(struct window* win);

// Получить окно по id
struct window* window_get_by_id(unsigned int id);

// Получить количество окон
unsigned int window_get_count();

#endif

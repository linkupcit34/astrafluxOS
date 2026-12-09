// Система виджетов (кнопки, метки, панели) — скелет для графической оболочки

#include "widget.h"
#include "gfx.h"
#include "string.h"
#include "../api/kernel_functions.h"

struct widget WIDGETS[MAX_WIDGETS];
unsigned int WIDGET_COUNT = 0;

void widget_init(){
    WIDGET_COUNT = 0;
    for (unsigned int i = 0; i < MAX_WIDGETS; i++){
        WIDGETS[i].visible = false;
        WIDGETS[i].enabled = true;
    }
}

struct widget* widget_button(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* text){
    if (WIDGET_COUNT >= MAX_WIDGETS) return 0;

    struct widget* w = &WIDGETS[WIDGET_COUNT];
    w->id = WIDGET_COUNT;
    w->type = WIDGET_BUTTON;
    w->state = WIDGET_STATE_NORMAL;
    w->visible = true;
    w->enabled = true;
    w->x = x;
    w->y = y;
    w->w = w;
    w->h = h;
    w->bg_color = 0x17;
    w->border_color = 0x0F;
    w->text_color = 0x0F;

    int i = 0;
    while (text[i] != '\0' && i < 63){
        w->title[i] = text[i];
        i++;
    }
    w->title[i] = '\0';

    w->on_click = 0;
    w->on_draw = 0;
    w->on_hover = 0;

    WIDGET_COUNT++;
    return w;
}

struct widget* widget_label(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* text){
    if (WIDGET_COUNT >= MAX_WIDGETS) return 0;

    struct widget* w = &WIDGETS[WIDGET_COUNT];
    w->id = WIDGET_COUNT;
    w->type = WIDGET_LABEL;
    w->state = WIDGET_STATE_NORMAL;
    w->visible = true;
    w->enabled = true;
    w->x = x;
    w->y = y;
    w->w = w;
    w->h = h;
    w->bg_color = 0x00; // прозрачный фон
    w->border_color = 0x00;
    w->text_color = 0x0F;

    int i = 0;
    while (text[i] != '\0' && i < 63){
        w->title[i] = text[i];
        i++;
    }
    w->title[i] = '\0';

    w->on_click = 0;
    w->on_draw = 0;
    w->on_hover = 0;

    WIDGET_COUNT++;
    return w;
}

struct widget* widget_panel(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char bg_color){
    if (WIDGET_COUNT >= MAX_WIDGETS) return 0;

    struct widget* w = &WIDGETS[WIDGET_COUNT];
    w->id = WIDGET_COUNT;
    w->type = WIDGET_PANEL;
    w->state = WIDGET_STATE_NORMAL;
    w->visible = true;
    w->enabled = true;
    w->x = x;
    w->y = y;
    w->w = w;
    w->h = h;
    w->bg_color = bg_color;
    w->border_color = 0x0F;
    w->text_color = 0x0F;
    w->title[0] = '\0';

    w->on_click = 0;
    w->on_draw = 0;
    w->on_hover = 0;

    WIDGET_COUNT++;
    return w;
}

void widget_draw_all(){
    for (unsigned int i = 0; i < WIDGET_COUNT; i++){
        struct widget* w = &WIDGETS[i];
        if (!w->visible) continue;

        if (w->on_draw != 0){
            w->on_draw(w);
        } else {
            // Отрисовка по умолчанию в зависимости от типа
            switch (w->type){
                case WIDGET_BUTTON:
                    _gfx_fill_rect(w->x, w->y, w->w, w->h, w->bg_color, 0);
                    _gfx_draw_rect(w->x, w->y, w->w, w->h, w->border_color, 0);
                    break;

                case WIDGET_PANEL:
                    _gfx_fill_rect(w->x, w->y, w->w, w->h, w->bg_color, 0);
                    _gfx_draw_rect(w->x, w->y, w->w, w->h, w->border_color, 0);
                    break;

                case WIDGET_LABEL:
                    // Текст будет рисоваться отдельно (нужен шрифт)
                    break;

                default:
                    break;
            }
        }
    }
}

void widget_handle_click(signed char x, signed char y){
    for (unsigned int i = 0; i < WIDGET_COUNT; i++){
        struct widget* w = &WIDGETS[i];
        if (!w->visible || !w->enabled) continue;
        if (x >= w->x && x < w->x + w->w && y >= w->y && y < w->y + w->h){
            w->state = WIDGET_STATE_PRESSED;
            if (w->on_click != 0){
                w->on_click(w);
            }
            return;
        }
    }
}

void widget_handle_hover(signed char x, signed char y){
    for (unsigned int i = 0; i < WIDGET_COUNT; i++){
        struct widget* w = &WIDGETS[i];
        if (!w->visible || !w->enabled) continue;
        bool inside = (x >= w->x && x < w->x + w->w && y >= w->y && y < w->y + w->h);
        if (inside && w->state != WIDGET_STATE_PRESSED){
            w->state = WIDGET_STATE_HOVERED;
            if (w->on_hover != 0){
                w->on_hover(w);
            }
        } else if (!inside && w->state == WIDGET_STATE_HOVERED){
            w->state = WIDGET_STATE_NORMAL;
        }
    }
}

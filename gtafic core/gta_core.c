// Ядро графической оболочки (Windows-уровень, вдохновлено Ubuntu)
// Реализация базовых функций отрисовки окон и виджетов

#include "gta_core.h"
#include "../src/libs/gfx.h"
#include "../src/libs/string.h"
#include "../src/libs/time.h"
#include "../src/api/kernel_functions.h"

struct gta_window GTA_WINDOWS[GTA_MAX_WINDOWS];
unsigned int GTA_WINDOW_COUNT = 0;

struct gta_widget GTA_WIDGETS[GTA_MAX_WIDGETS];
unsigned int GTA_WIDGET_COUNT = 0;

unsigned int GTA_FOCUSED_WINDOW = 0;

static unsigned char GTA_NEXT_Z = 0;
static bool GTA_INITIALIZED = false;

// Цвета темы (Ubuntu-стиль)
static unsigned char THEME_BG        = 0x01;   // Темно-фиолетовый фон
static unsigned char THEME_PANEL     = 0x0E;   // Оранжевая панель
static unsigned char THEME_WINDOW_BG = 0x07;   // Светло-серое окно
static unsigned char THEME_TITLE_BG  = 0x0E;   // Оранжевая заголовок
static unsigned char THEME_TITLE_TX  = 0x0F;   // Белый текст заголовка
static unsigned char THEME_BORDER    = 0x0F;   // Белая граница
static unsigned char THEME_BUTTON_BG = 0x07;   // Серые кнопки
static unsigned char THEME_BUTTON_TX = 0x0F;   // Белый текст кнопок

void gta_core_init(){
    GTA_WINDOW_COUNT = 0;
    GTA_WIDGET_COUNT = 0;
    GTA_FOCUSED_WINDOW = 0;
    GTA_NEXT_Z = 0;
    GTA_INITIALIZED = true;

    // Переключаем в графический режим
    struct dev_info* gfx = devman_get_first_device_by_specs(DEV_TYPE_VIRT, DEV_UNKNOW, VIRT_DISPLAY_CONTROLLER, VIRT_DISPLAY_VGA);
    if (gfx != 0 && gfx->driver != 0){
        _gfx_set_mode(0x13, gfx->id);
        _gfx_clear(THEME_BG, gfx->id);
    }
}

struct gta_window* gta_create_window(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* title){
    if (GTA_WINDOW_COUNT >= GTA_MAX_WINDOWS) return 0;

    struct gta_window* win = &GTA_WINDOWS[GTA_WINDOW_COUNT];
    win->base.id = GTA_WINDOW_COUNT;
    win->base.type = GTA_WIDGET_WINDOW;
    win->base.state = GTA_WIDGET_NORMAL;
    win->base.visible = true;
    win->base.enabled = true;
    win->base.x = x;
    win->base.y = y;
    win->base.w = w;
    win->base.h = h;
    win->base.bg_color = THEME_WINDOW_BG;
    win->base.border_color = THEME_BORDER;
    win->base.text_color = THEME_TITLE_TX;

    int i = 0;
    while (title[i] != '\0' && i < 63){
        win->base.title[i] = title[i];
        i++;
    }
    win->base.title[i] = '\0';

    win->win_state = GTA_WIN_NORMAL;
    win->z_index = GTA_NEXT_Z++;
    win->has_title_bar = true;
    win->can_move = true;
    win->can_resize = true;
    win->can_close = true;
    win->title_bar_height = GTA_TITLE_BAR_HEIGHT;
    win->on_close = 0;
    win->on_move = 0;
    win->on_draw_content = 0;

    if (GTA_WINDOW_COUNT == 0){
        win->base.focused = true;
        GTA_FOCUSED_WINDOW = win->base.id;
    } else {
        win->base.focused = false;
    }

    GTA_WINDOW_COUNT++;
    return win;
}

struct gta_widget* gta_create_button(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* text){
    if (GTA_WIDGET_COUNT >= GTA_MAX_WIDGETS) return 0;

    struct gta_widget* w = &GTA_WIDGETS[GTA_WIDGET_COUNT];
    w->id = GTA_WIDGET_COUNT;
    w->type = GTA_WIDGET_BUTTON;
    w->state = GTA_WIDGET_NORMAL;
    w->visible = true;
    w->enabled = true;
    w->x = x;
    w->y = y;
    w->w = w;
    w->h = h;
    w->bg_color = THEME_BUTTON_BG;
    w->border_color = THEME_BORDER;
    w->text_color = THEME_BUTTON_TX;

    int i = 0;
    while (text[i] != '\0' && i < 63){
        w->title[i] = text[i];
        i++;
    }
    w->title[i] = '\0';

    w->on_click = 0;
    w->on_draw = 0;
    w->on_hover = 0;

    GTA_WIDGET_COUNT++;
    return w;
}

struct gta_widget* gta_create_label(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char* text){
    if (GTA_WIDGET_COUNT >= GTA_MAX_WIDGETS) return 0;

    struct gta_widget* w = &GTA_WIDGETS[GTA_WIDGET_COUNT];
    w->id = GTA_WIDGET_COUNT;
    w->type = GTA_WIDGET_LABEL;
    w->state = GTA_WIDGET_NORMAL;
    w->visible = true;
    w->enabled = true;
    w->x = x;
    w->y = y;
    w->w = w;
    w->h = h;
    w->bg_color = THEME_BG; // прозрачный
    w->border_color = THEME_BG;
    w->text_color = THEME_TITLE_TX;

    int i = 0;
    while (text[i] != '\0' && i < 63){
        w->title[i] = text[i];
        i++;
    }
    w->title[i] = '\0';

    w->on_click = 0;
    w->on_draw = 0;
    w->on_hover = 0;

    GTA_WIDGET_COUNT++;
    return w;
}

struct gta_widget* gta_create_panel(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char bg_color){
    if (GTA_WIDGET_COUNT >= GTA_MAX_WIDGETS) return 0;

    struct gta_widget* w = &GTA_WIDGETS[GTA_WIDGET_COUNT];
    w->id = GTA_WIDGET_COUNT;
    w->type = GTA_WIDGET_PANEL;
    w->state = GTA_WIDGET_NORMAL;
    w->visible = true;
    w->enabled = true;
    w->x = x;
    w->y = y;
    w->w = w;
    w->h = h;
    w->bg_color = bg_color;
    w->border_color = THEME_BORDER;
    w->text_color = THEME_TITLE_TX;
    w->title[0] = '\0';

    w->on_click = 0;
    w->on_draw = 0;
    w->on_hover = 0;

    GTA_WIDGET_COUNT++;
    return w;
}

void gta_draw_window_border(struct gta_window* win){
    // Внешняя граница окна
    _gfx_fill_rect(win->base.x, win->base.y, win->base.w, win->base.h, win->base.border_color, 0);

    // Заголовок окна
    if (win->has_title_bar){
        unsigned char title_bg = (win->base.focused) ? THEME_TITLE_BG : 0x08;
        _gfx_fill_rect(win->base.x + 2, win->base.y + 2,
                       win->base.w - 4, win->title_bar_height, title_bg, 0);
        _gfx_draw_rect(win->base.x + 2, win->base.y + 2,
                       win->base.w - 4, win->title_bar_height,
                       win->base.border_color, 0);

        // Текст заголовка (заглушка — цветной прямоугольник как текст)
        // В полноценной версии здесь будет растровый шрифт
        _gfx_fill_rect(win->base.x + 6, win->base.y + 6, 4, 4, win->base.text_color, 0);
        _gfx_fill_rect(win->base.x + 11, win->base.y + 6, 4, 4, win->base.text_color, 0);

        // Кнопка закрытия (X) — красный квадрат в правом углу заголовка
        if (win->can_close){
            _gfx_fill_rect(win->base.x + win->base.w - 10, win->base.y + 4, 6, 6, 0x04, 0);
            _gfx_draw_rect(win->base.x + win->base.w - 10, win->base.y + 4, 6, 6, 0x0F, 0);
        }
    }

    // Внутренняя область окна (под заголовком)
    unsigned short content_y = win->has_title_bar ? win->base.y + win->title_bar_height + 2 : win->base.y + 2;
    unsigned short content_h = win->has_title_bar ? win->base.h - win->title_bar_height - 4 : win->base.h - 4;
    _gfx_fill_rect(win->base.x + 2, content_y, win->base.w - 4, content_h, win->base.bg_color, 0);
}

void gta_draw_button(struct gta_widget* btn){
    unsigned char bg = btn->bg_color;
    if (btn->state == GTA_WIDGET_HOVERED) bg = 0x0E; // оранжевый при наведении
    if (btn->state == GTA_WIDGET_PRESSED) bg = 0x0C; // темно-оранжевый при нажатии

    _gfx_fill_rect(btn->x, btn->y, btn->w, btn->h, bg, 0);
    _gfx_draw_rect(btn->x, btn->y, btn->w, btn->h, btn->border_color, 0);
}

void gta_draw_label(struct gta_widget* lbl){
    // Текст метки — заглушка (цветные пиксели)
    _gfx_fill_rect(lbl->x, lbl->y, lbl->w, lbl->h, lbl->bg_color, 0);
}

void gta_draw_panel(struct gta_widget* panel){
    _gfx_fill_rect(panel->x, panel->y, panel->w, panel->h, panel->bg_color, 0);
    _gfx_draw_rect(panel->x, panel->y, panel->w, panel->h, panel->border_color, 0);
}

void gta_draw_all(){
    if (!GTA_INITIALIZED) return;

    // Отрисовываем окна от нижнего к верхнему (по z-индексу)
    for (unsigned int i = 0; i < GTA_WINDOW_COUNT; i++){
        for (unsigned int j = i + 1; j < GTA_WINDOW_COUNT; j++){
            if (GTA_WINDOWS[i].z_index > GTA_WINDOWS[j].z_index){
                struct gta_window tmp = GTA_WINDOWS[i];
                GTA_WINDOWS[i] = GTA_WINDOWS[j];
                GTA_WINDOWS[j] = tmp;
            }
        }
    }

    for (unsigned int i = 0; i < GTA_WINDOW_COUNT; i++){
        struct gta_window* win = &GTA_WINDOWS[i];
        if (!win->base.visible || win->win_state == GTA_WIN_CLOSED) continue;
        if (win->win_state == GTA_WIN_MINIMIZED) continue;

        gta_draw_window_border(win);

        // Пользовательский рисунок содержимого окна
        if (win->on_draw_content != 0){
            win->on_draw_content(win);
        }
    }

    // Отрисовываем виджеты поверх окон
    for (unsigned int i = 0; i < GTA_WIDGET_COUNT; i++){
        struct gta_widget* w = &GTA_WIDGETS[i];
        if (!w->visible) continue;

        if (w->on_draw != 0){
            w->on_draw(w);
        } else {
            switch (w->type){
                case GTA_WIDGET_BUTTON:   gta_draw_button(w); break;
                case GTA_WIDGET_LABEL:    gta_draw_label(w); break;
                case GTA_WIDGET_PANEL:    gta_draw_panel(w); break;
                default: break;
            }
        }
    }
}

void gta_handle_click(signed char x, signed char y, unsigned char buttons){
    if (!(buttons & 0b00000001)) return;

    // Сначала проверяем виджеты
    for (unsigned int i = 0; i < GTA_WIDGET_COUNT; i++){
        struct gta_widget* w = &GTA_WIDGETS[i];
        if (!w->visible || !w->enabled) continue;
        if (x >= w->x && x < w->x + w->w && y >= w->y && y < w->y + w->h){
            w->state = GTA_WIDGET_PRESSED;
            if (w->on_click != 0){
                w->on_click(w);
            }
            return;
        }
    }

    // Затем окна (сначала верхние)
    for (int i = GTA_WINDOW_COUNT - 1; i >= 0; i--){
        struct gta_window* win = &GTA_WINDOWS[i];
        if (!win->base.visible) continue;
        if (x >= win->base.x && x < win->base.x + win->base.w &&
            y >= win->base.y && y < win->base.y + win->base.h){
            GTA_FOCUSED_WINDOW = win->base.id;
            for (unsigned int j = 0; j < GTA_WINDOW_COUNT; j++){
                GTA_WINDOWS[j].base.focused = (GTA_WINDOWS[j].base.id == win->base.id);
            }
            if (win->on_click != 0){
                // on_click в окне — через базовый виджет
            }
            return;
        }
    }
}

void gta_handle_mouse_move(signed char x, signed char y){
    // Наведение на виджеты
    for (unsigned int i = 0; i < GTA_WIDGET_COUNT; i++){
        struct gta_widget* w = &GTA_WIDGETS[i];
        if (!w->visible || !w->enabled) continue;
        bool inside = (x >= w->x && x < w->x + w->w && y >= w->y && y < w->y + w->h);
        if (inside && w->state != GTA_WIDGET_PRESSED){
            w->state = GTA_WIDGET_HOVERED;
            if (w->on_hover != 0){
                w->on_hover(w);
            }
        } else if (!inside && w->state == GTA_WIDGET_HOVERED){
            w->state = GTA_WIDGET_NORMAL;
        }
    }
}

void gta_redraw(){
    gta_draw_all();
}



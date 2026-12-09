#ifndef INCL_LIB_ANIM
#define INCL_LIB_ANIM

#include "types.h"

// Типы анимации
enum anim_type{
    ANIM_LINEAR = 0,
    ANIM_EASE_IN = 1,
    ANIM_EASE_OUT = 2,
    ANIM_EASE_IN_OUT = 3
};

// Состояние анимации
enum anim_state{
    ANIM_STOPPED = 0,
    ANIM_RUNNING = 1,
    ANIM_FINISHED = 2
};

// Один кадр анимации (целевое значение)
struct anim_frame{
    unsigned int start_value;
    unsigned int end_value;
    unsigned int current_value;
    unsigned int duration_ticks;   // Длительность в тиках
    unsigned int elapsed_ticks;    // Прошло тиков
    enum anim_type type;
    bool active;
};

#define MAX_ANIMATIONS 16

struct animation{
    unsigned int id;
    enum anim_state state;
    struct anim_frame frames[MAX_ANIMATIONS];
    unsigned int frame_count;
    unsigned int current_frame;
    unsigned int total_ticks;
    unsigned int elapsed_ticks;
    void (*on_update)(unsigned int value);  // Callback при изменении значения
    void (*on_complete)(void);               // Callback по окончании
};

// Инициализация анимационной системы
void anim_init();

// Создать анимацию
struct animation* anim_create(unsigned int duration_ticks);

// Добавить кадр в анимацию
void anim_add_frame(struct animation* anim, unsigned int start, unsigned int end, unsigned int duration_ticks, enum anim_type type);

// Запустить анимацию
void anim_start(struct animation* anim);

// Обновить все анимации (вызывается каждый тик)
void anim_update_all();

// Вычислить значение с учетом типа анимации
unsigned int anim_ease(enum anim_type type, unsigned int current, unsigned int total, unsigned int start, unsigned int end);

#endif

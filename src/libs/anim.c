// Фреймворк анимации для плавных переходов в графической оболочке

#include "anim.h"
#include "time.h"
#include "string.h"

struct animation ANIMATIONS[MAX_ANIMATIONS];
unsigned int ANIMATION_COUNT = 0;

void anim_init(){
    ANIMATION_COUNT = 0;
    for (unsigned int i = 0; i < MAX_ANIMATIONS; i++){
        ANIMATIONS[i].state = ANIM_STOPPED;
        ANIMATIONS[i].frame_count = 0;
    }
}

struct animation* anim_create(unsigned int duration_ticks){
    if (ANIMATION_COUNT >= MAX_ANIMATIONS) return 0;

    struct animation* anim = &ANIMATIONS[ANIMATION_COUNT];
    anim->id = ANIMATION_COUNT;
    anim->state = ANIM_STOPPED;
    anim->frame_count = 0;
    anim->current_frame = 0;
    anim->total_ticks = duration_ticks;
    anim->elapsed_ticks = 0;
    anim->on_update = 0;
    anim->on_complete = 0;

    ANIMATION_COUNT++;
    return anim;
}

void anim_add_frame(struct animation* anim, unsigned int start, unsigned int end, unsigned int duration_ticks, enum anim_type type){
    if (anim->frame_count >= MAX_ANIMATIONS) return;

    struct anim_frame* frame = &anim->frames[anim->frame_count];
    frame->start_value = start;
    frame->end_value = end;
    frame->current_value = start;
    frame->duration_ticks = duration_ticks;
    frame->elapsed_ticks = 0;
    frame->type = type;
    frame->active = true;

    anim->frame_count++;
}

void anim_start(struct animation* anim){
    anim->state = ANIM_RUNNING;
    anim->elapsed_ticks = 0;
    anim->current_frame = 0;

    if (anim->frame_count > 0){
        anim->frames[0].current_value = anim->frames[0].start_value;
        if (anim->on_update != 0){
            anim->on_update(anim->frames[0].start_value);
        }
    }
}

unsigned int anim_ease(enum anim_type type, unsigned int current, unsigned int total, unsigned int start, unsigned int end){
    if (total == 0) return end;
    if (current >= total) return end;

    float t = (float)current / (float)total;
    float delta = (float)(end - start);
    float result = 0.0f;

    switch (type){
        case ANIM_LINEAR:
            result = t;
            break;

        case ANIM_EASE_IN:
            result = t * t;
            break;

        case ANIM_EASE_OUT:
            result = 1.0f - (1.0f - t) * (1.0f - t);
            break;

        case ANIM_EASE_IN_OUT:
            if (t < 0.5f){
                result = 2.0f * t * t;
            } else {
                result = -1.0f + (4.0f - 2.0f * t) * t;
            }
            break;

        default:
            result = t;
            break;
    }

    return (unsigned int)((float)start + delta * result);
}

void anim_update_all(){
    unsigned int ticks = _get_ticks(0);

    for (unsigned int i = 0; i < ANIMATION_COUNT; i++){
        struct animation* anim = &ANIMATIONS[i];
        if (anim->state != ANIM_RUNNING) continue;

        // Проверяем завершение текущего кадра
        if (anim->current_frame < anim->frame_count){
            struct anim_frame* frame = &anim->frames[anim->current_frame];

            if (frame->elapsed_ticks < frame->duration_ticks){
                frame->elapsed_ticks++;
                anim->elapsed_ticks++;

                unsigned int val = anim_ease(frame->type, frame->elapsed_ticks, frame->duration_ticks,
                                             frame->start_value, frame->end_value);
                frame->current_value = val;

                if (anim->on_update != 0){
                    anim->on_update(val);
                }
            } else {
                // Кадр завершен — переходим к следующему
                frame->current_value = frame->end_value;
                if (anim->on_update != 0){
                    anim->on_update(frame->end_value);
                }

                anim->current_frame++;
                if (anim->current_frame < anim->frame_count){
                    anim->frames[anim->current_frame].elapsed_ticks = 0;
                    anim->frames[anim->current_frame].current_value = anim->frames[anim->current_frame].start_value;
                } else {
                    // Все кадры завершены
                    anim->state = ANIM_FINISHED;
                    if (anim->on_complete != 0){
                        anim->on_complete();
                    }
                }
            }
        }
    }
}

// Реализация фреймворка анимации

#include "gta_anim.h"
#include "../src/libs/time.h"

struct gta_animation GTA_ANIMATIONS[GTA_MAX_ANIMATIONS];
unsigned int GTA_ANIMATION_COUNT = 0;

void gta_anim_init(){
    GTA_ANIMATION_COUNT = 0;
    for (unsigned int i = 0; i < GTA_MAX_ANIMATIONS; i++){
        GTA_ANIMATIONS[i].state = GTA_ANIM_STOPPED;
        GTA_ANIMATIONS[i].frame_count = 0;
    }
}

struct gta_animation* gta_anim_create(unsigned int duration_ticks){
    if (GTA_ANIMATION_COUNT >= GTA_MAX_ANIMATIONS) return 0;

    struct gta_animation* anim = &GTA_ANIMATIONS[GTA_ANIMATION_COUNT];
    anim->id = GTA_ANIMATION_COUNT;
    anim->state = GTA_ANIM_STOPPED;
    anim->frame_count = 0;
    anim->current_frame = 0;
    anim->total_ticks = duration_ticks;
    anim->elapsed_ticks = 0;
    anim->on_update = 0;
    anim->on_complete = 0;

    GTA_ANIMATION_COUNT++;
    return anim;
}

void gta_anim_add_frame(struct gta_animation* anim, unsigned int start, unsigned int end,
                        unsigned int duration_ticks, enum gta_anim_type type){
    if (anim->frame_count >= GTA_MAX_ANIMATIONS) return;

    struct gta_anim_frame* frame = &anim->frames[anim->frame_count];
    frame->start_value = start;
    frame->end_value = end;
    frame->current_value = start;
    frame->duration_ticks = duration_ticks;
    frame->elapsed_ticks = 0;
    frame->type = type;
    frame->active = true;

    anim->frame_count++;
}

void gta_anim_start(struct gta_animation* anim){
    anim->state = GTA_ANIM_RUNNING;
    anim->elapsed_ticks = 0;
    anim->current_frame = 0;

    if (anim->frame_count > 0){
        anim->frames[0].current_value = anim->frames[0].start_value;
        if (anim->on_update != 0){
            anim->on_update(anim->frames[0].start_value);
        }
    }
}

unsigned int gta_anim_ease(enum gta_anim_type type, unsigned int current, unsigned int total,
                           unsigned int start, unsigned int end){
    if (total == 0) return end;
    if (current >= total) return end;

    float t = (float)current / (float)total;
    float delta = (float)(end - start);
    float result = 0.0f;

    switch (type){
        case GTA_ANIM_LINEAR:
            result = t;
            break;
        case GTA_ANIM_EASE_IN:
            result = t * t;
            break;
        case GTA_ANIM_EASE_OUT:
            result = 1.0f - (1.0f - t) * (1.0f - t);
            break;
        case GTA_ANIM_EASE_INOUT:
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

void gta_anim_update_all(){
    unsigned int ticks = _get_ticks(0);

    for (unsigned int i = 0; i < GTA_ANIMATION_COUNT; i++){
        struct gta_animation* anim = &GTA_ANIMATIONS[i];
        if (anim->state != GTA_ANIM_RUNNING) continue;

        if (anim->current_frame < anim->frame_count){
            struct gta_anim_frame* frame = &anim->frames[anim->current_frame];

            if (frame->elapsed_ticks < frame->duration_ticks){
                frame->elapsed_ticks++;
                anim->elapsed_ticks++;

                unsigned int val = gta_anim_ease(frame->type, frame->elapsed_ticks,
                                                 frame->duration_ticks,
                                                 frame->start_value, frame->end_value);
                frame->current_value = val;

                if (anim->on_update != 0){
                    anim->on_update(val);
                }
            } else {
                frame->current_value = frame->end_value;
                if (anim->on_update != 0){
                    anim->on_update(frame->end_value);
                }

                anim->current_frame++;
                if (anim->current_frame < anim->frame_count){
                    anim->frames[anim->current_frame].elapsed_ticks = 0;
                    anim->frames[anim->current_frame].current_value =
                        anim->frames[anim->current_frame].start_value;
                } else {
                    anim->state = GTA_ANIM_FINISHED;
                    if (anim->on_complete != 0){
                        anim->on_complete();
                    }
                }
            }
        }
    }
}



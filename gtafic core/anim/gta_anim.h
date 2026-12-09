// Фреймворк анимации для плавных переходов (как в Ubuntu/Windows)

#ifndef INCL_GTA_ANIM
#define INCL_GTA_ANIM

#include "../src/libs/types.h"

enum gta_anim_type{
    GTA_ANIM_LINEAR    = 0,
    GTA_ANIM_EASE_IN   = 1,
    GTA_ANIM_EASE_OUT  = 2,
    GTA_ANIM_EASE_INOUT = 3
};

enum gta_anim_state{
    GTA_ANIM_STOPPED   = 0,
    GTA_ANIM_RUNNING   = 1,
    GTA_ANIM_FINISHED  = 2
};

struct gta_anim_frame{
    unsigned int start_value;
    unsigned int end_value;
    unsigned int current_value;
    unsigned int duration_ticks;
    unsigned int elapsed_ticks;
    enum gta_anim_type type;
    bool active;
};

#define GTA_MAX_ANIMATIONS 16

struct gta_animation{
    unsigned int id;
    enum gta_anim_state state;
    struct gta_anim_frame frames[GTA_MAX_ANIMATIONS];
    unsigned int frame_count;
    unsigned int current_frame;
    unsigned int total_ticks;
    unsigned int elapsed_ticks;
    void (*on_update)(unsigned int value);
    void (*on_complete)(void);
};

extern struct gta_animation GTA_ANIMATIONS[GTA_MAX_ANIMATIONS];
extern unsigned int GTA_ANIMATION_COUNT;

void gta_anim_init();
struct gta_animation* gta_anim_create(unsigned int duration_ticks);
void gta_anim_add_frame(struct gta_animation* anim, unsigned int start, unsigned int end,
                        unsigned int duration_ticks, enum gta_anim_type type);
void gta_anim_start(struct gta_animation* anim);
void gta_anim_update_all();
unsigned int gta_anim_ease(enum gta_anim_type type, unsigned int current, unsigned int total,
                           unsigned int start, unsigned int end);

#endif



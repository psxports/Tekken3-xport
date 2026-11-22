#ifndef ACTOR_RENDER_H
#define ACTOR_RENDER_H

#include <stddef.h>

#include "xport.h"
#include "psx.h"
#include "actor_pose.h"
#include "actor_resource.h"
#include "model_resource.h"
#include "resource_queue.h"

enum
{
    ACTOR_AUX_PROJECT_WORDS = 87
};

typedef struct
{
    uint32 enabled;
    ACTOR_POSE_NODE *node;
    ACTOR_MODEL_RECORD *models[2];
    ACTOR_PACKET_CURSOR packets[2][2];
} ACTOR_RENDER_PART;

typedef union
{
    struct
    {
        uint16 x, depth;
    };

    uint32 packed;
} ACTOR_RENDER_SCREEN;

typedef char ACTOR_RENDER_SCREEN_ALIAS[(sizeof(ACTOR_RENDER_SCREEN) == sizeof(uint32) && offsetof(ACTOR_RENDER_SCREEN, x) == 0 && offsetof(ACTOR_RENDER_SCREEN, depth) == sizeof(uint16)) ? 1 : -1];

typedef struct
{
    uint16 cur, target, step;
} ACTOR_TEXTURE_CHANNEL;

typedef struct
{
    ACTOR_RENDER_PART parts[22];
    ACTOR_AUX_RESOURCE *packet_resource;
    ACTOR_RENDER_SCREEN scr;
    ACTOR_TEXTURE_CHANNEL tex[3];
    uint8 sequence_active, sequence_frame, sequence_state, sequence_hold;
    uint16 switch_timer;
    uint8 switch_state, sel_frame;
    uint8 tex_offset[2];
    uint16 sway_ticks;
} ACTOR_RENDER_ACTOR;

typedef struct
{
    uint8 enabled;
    uint8 r;
    uint8 g;
    uint8 b;
} ACTOR_RENDER_TINT;

typedef struct
{
    uint32 scr[128];
    sint16 depth[128];
    uint32 color[128];
} ACTOR_GEOMETRY_CACHE;

typedef struct
{
    ACTOR_RENDER_ACTOR actor[3];
    ACTOR_GEOMETRY_CACHE geometry_cache;
    uint32 light_color;
    uint8 dither_phase;
    uint8 tex_frame[2];
    uint8 hit_flash[2];
    ACTOR_RENDER_TINT training_tint[2];
    MATRIX light_matrix;
    MATRIX color_matrix;
    uint32 light_pulse_origin[3];
    uint32 light_pulse_ticks;
} ACTOR_RENDER_STATE;

extern ACTOR_RENDER_STATE actor_render_state;

MATRIX *actor_render_get_light_matrix(void);
const MATRIXF *actor_render_get_native_light(void);
uint32 actor_render_init_lighting(uint32 idx);
uint32 actor_render_reset_light_pulse(void);
extern const uint8 actor_light_pulse_orange[3];
extern const uint8 actor_light_pulse_b[3];
uint32 actor_render_stage_auxiliary_color(uint32 idx);
uint32 actor_render_get_stage_shear(uint32 stage, uint32 *yaw_output, uint32 *pitch_output);
uint32 actor_render_start_light_pulse(const uint32 *pos, const uint8 *color);
uint32 actor_render_advance_light_pulse(void);
uint32 actor_render_apply_light_pulse(const uint32 *pos);

uint32 actor_render_select_light_color(uint32 idx);
uint32 actor_render_advance_dither(void);
uint32 actor_render_reset_hit_flash(void);
void actor_render_mark_hit_flash(const ACTOR_IDENTITY *actor);

extern const uint8 actor_render_pos_map[22];

ACTOR_MODEL_RESOURCE_SOURCE actor_render_get_model_src(uint32 idx);
ACTOR_AUX_RESOURCE_SOURCE actor_render_get_auxiliary_src(uint32 idx);

uint32 actor_load_resources(const ACTOR_IDENTITY *actor, ACTOR_MODEL_RESOURCE_SOURCE *model_output, ACTOR_AUX_RESOURCE_SOURCE *extra_output);
void actor_render_load_resources(const ACTOR_IDENTITY *object, RESOURCE_ARCHIVE_SECTION archive_src, ACTOR_MODEL_RESOURCE_SOURCE model, ACTOR_AUX_RESOURCE_SOURCE extra);
uint32 actor_render_default_tex_selector(const ACTOR_IDENTITY *object);
uint32 actor_render_set_default_tex_target(const ACTOR_IDENTITY *object, uint32 val);
uint32 actor_render_set_alternate_tex_target(const ACTOR_IDENTITY *object, uint32 val);
uint32 actor_render_update_tex_animation(const ACTOR_IDENTITY *actor, REPLAY_ACTOR_TRACK track);
uint32 actor_render_init(const ACTOR_IDENTITY *object, ACTOR_MODEL_RECORD *recs, ACTOR_AUX_RESOURCE *resource);
uint32 actor_render_reset_attributes(const ACTOR_IDENTITY *object);

uint32 actor_render_update_pose(const ACTOR_IDENTITY *actor, REPLAY_ACTOR_TRACK track);

uint32 actor_render_update_frame(const ACTOR_IDENTITY *object, REPLAY_ACTOR_TRACK track);

uint32 actor_render_update_tex_switch(const ACTOR_IDENTITY *actor);
uint32 actor_render_set_tex_target(const ACTOR_IDENTITY *object, uint32 mode, uint32 idx, uint32 val);

uint32 actor_render_draw_actor(const ACTOR_IDENTITY *actor);

void actor_render_set_composed_gte_matrix(MATRIX *left, const MATRIX *right);

uint32 actor_render_update_actors(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second, const ACTOR_IDENTITY *third);

#endif

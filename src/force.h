#ifndef FORCE_H
#define FORCE_H

#include "xport.h"
#include "match.h"
#include "actor.h"
#include "geometry.h"

typedef struct FORCE_COMMAND
{
    sint32 pos;
    sint16 kind;
    sint16 x;
    sint16 z;
    sint16 argument;
    sint16 parameter;
} FORCE_COMMAND;

typedef struct FORCE_SPAWN_ENTRY
{
    uint16 model;
    sint16 enemy_kind;
} FORCE_SPAWN_ENTRY;

typedef struct FORCE_SCRIPT_STATE
{
    const FORCE_COMMAND *cursor;
    uint32 defeated_count;
    uint32 wait_count;
    uint32 spawn_pending;
    uint32 spawn_limit;
    const FORCE_SPAWN_ENTRY *spawn_cursor;
    uint32 result_start_time;
    uint32 result_elapsed_time;
    uint32 result_remaining_time;
    uint32 actor_swap_ticks;
    uint32 simulation_ticks;
    uint32 phase;
    uint32 phase_timer;
    uint32 health_bonus;
    uint32 bonus_stage_unlocked;
    uint32 key_reward;
    uint32 end_active;
    uint32 boss_stage;
    uint32 stage_idx;
} FORCE_SCRIPT_STATE;

extern FORCE_SCRIPT_STATE force_script;

typedef struct FORCE_PLAYER_STATE
{
    uint32 human_pad;
    const ACTOR_IDENTITY *actor;
    const ACTOR_IDENTITY *opponents[2];
} FORCE_PLAYER_STATE;

extern FORCE_PLAYER_STATE force_player;

const ACTOR_IDENTITY *force_primary_actor(void);
const ACTOR_IDENTITY *force_opponent_actor(uint32 idx);

typedef struct FORCE_RUN_STATE
{
    uint32 key_count;
    uint32 score;
    uint32 rec_score;
} FORCE_RUN_STATE;

extern FORCE_RUN_STATE force_run;

typedef struct FORCE_PORTRAIT
{
    uint32 tex;
    uint16 page;
    uint16 pal;
} FORCE_PORTRAIT;

typedef struct FORCE_BALL_STATE
{
    union {
        uint32 settle_ticks;
        sint16 width[2];
    } shared;
    sint16 third_width;
    FORCE_PORTRAIT portrait[3];
} FORCE_BALL_STATE;

extern FORCE_BALL_STATE force_ball;

uint32 force_init_portraits(uint32 side, uint32 character, uint32 variant);
uint32 force_draw_portraits(void);
uint32 force_init_foreground(const uint8 *cfg, uint32 size);
uint32 force_draw_foreground(void);

enum { FORCE_RESOURCE_RANK = 7 };

typedef struct FORCE_HEALTH_GAUGE
{
    uint32 cached_health;
    uint16 target;
    uint16 disp;
    uint16 trailing;
    uint16 dir;
    uint16 x;
    uint16 y;
} FORCE_HEALTH_GAUGE;

typedef struct FORCE_COURT_STATE
{
    uint32 edge_scale[2];
    uint32 edge_bias[2];
    uint32 floor_scale;
    uint32 floor_bias;
    uint32 proj_x;
} FORCE_COURT_STATE;

typedef struct FORCE_STAGE_CAPTION
{
    const uint8 *text;
    uint32 encoded;
} FORCE_STAGE_CAPTION;

typedef struct FORCE_PRESENTATION_STATE
{
    FORCE_HEALTH_GAUGE gauges[3];
    CVECTOR hud_colors[4];
    uint32 first_visible;
    uint32 second_visible;
    uint32 camera_override;
    uint32 camera_buttons;
    uint32 camera_choice;
    uint32 camera_cooldown;
    PSX_RECT portrait_rect;
    PSX_RECT name_rect;
    uint32 stage_pos;
    uint32 stage_size;
    FORCE_STAGE_CAPTION stage_captions[5][2];
    uint8 stage_colors[8];
} FORCE_PRESENTATION_STATE;

extern FORCE_COURT_STATE force_court;
extern FORCE_PRESENTATION_STATE force_presentation;

void force_reset_hud_presentation(void);
void force_reset_stage_title(void);
uint32 force_court_edge(uint32 side, uint32 val);
uint32 force_court_floor(uint32 val);
uint32 force_reset_health_gauges(void);

typedef struct FORCE_CAMERA_STATE
{
    const ACTOR_IDENTITY *actor;
    uint32 center_x;
    uint32 base_y;
    uint32 base_z;
    uint32 pitch_q6;
    uint32 yaw_q6;
    uint32 focal_distance;
    uint32 mode;
    uint32 target_x;
    uint32 target_pitch_q6;
    uint32 left_threshold;
    uint32 right_threshold;
    uint32 min_x;
    uint32 max_x;
    uint32 ox;
} FORCE_CAMERA_STATE;

extern FORCE_CAMERA_STATE force_camera;

uint32 force_camera_set_mode(uint32 mode);
uint32 force_camera_init(void);
void force_camera_update(void);

uint32 force_configure_match(MATCH_SESSION *control);
uint32 force_init_stage(void);
void force_load_commands(const uint8 *data, uint32 size);
uint32 force_update(void);

typedef struct FORCE_ENEMY
{
    const ACTOR_IDENTITY *actor;
    uint16 popup_x;
    uint16 popup_y_q4;
    uint16 phase;
    uint16 reset_word;
    sint16 phase_deadline;
    uint16 enemy_kind;
    uint16 model;
    uint16 requested_model;
    uint16 popup_deadline;
    uint8 popup_active;
} FORCE_ENEMY;

extern FORCE_ENEMY force_enemies[2];

uint32 force_enemy_costume(uint32 stage, uint32 side);
FORCE_ENEMY *force_get_enemy(uint32 side);
uint32 force_draw_health(const ACTOR_IDENTITY *primary, const FORCE_ENEMY *second_rec, const FORCE_ENEMY *third_rec);
void force_prepare_boss(void);

typedef struct FORCE_PICKUP
{
    uint32 state;
    sint32 x;
    sint32 y;
    sint32 z;
    uint16 popup_x;
    uint16 popup_y_q4;
    uint32 popup_deadline;
} FORCE_PICKUP;

extern FORCE_PICKUP force_pickups[2];

uint32 force_reset_camera_override(void);
uint32 force_update_camera_override(uint32 side);
uint32 force_get_rec_score(void);
uint32 force_init_match(MATCH_SESSION *control);
uint32 force_finish_match(MATCH_SESSION *control);

uint32 force_draw_selection_shading(uint32 *ordering, uint32 packet);

uint32 force_prepare_frame_actors(const ACTOR_IDENTITY **output_primary, const ACTOR_IDENTITY **output_sel, const ACTOR_IDENTITY **output_other);

#endif

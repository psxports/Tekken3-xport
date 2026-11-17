#ifndef BALL_CONTROL_H
#define BALL_CONTROL_H

#include <stddef.h>

#include "xport.h"
#include "actor_ai.h"
#include "geometry.h"
#include "match.h"

enum { BALL_PLAYER_COUNT = 2 };

typedef struct BALL_EFFECT_RESOURCE_WIRE
{
    uint8 before_model_flags[2];
    uint16 model_flags;
    uint8 before_model_parent[64];
    uint32 model_parent_word;
    uint8 before_pos[32];
    uint32 pos[3];
    uint32 pos_tail;
    uint32 velocity[3];
    uint8 before_reset_first[4];
    uint32 reset_first;
    uint8 before_reset_second[4];
    uint32 reset_second;
    uint8 before_reset_third[24];
    uint32 reset_third;
    uint8 before_appearance[150];
    uint8 appearance;
    uint8 before_rotation_tail[7];
    uint16 rotation_tail;
} BALL_EFFECT_RESOURCE_WIRE;

typedef char BALL_EFFECT_RESOURCE_LAYOUT[
    (sizeof(BALL_EFFECT_RESOURCE_WIRE) == 336 &&
     offsetof(BALL_EFFECT_RESOURCE_WIRE, model_flags) == 2 &&
     offsetof(BALL_EFFECT_RESOURCE_WIRE, model_parent_word) == 68 &&
     offsetof(BALL_EFFECT_RESOURCE_WIRE, pos) == 104 &&
     offsetof(BALL_EFFECT_RESOURCE_WIRE, pos_tail) == 116 &&
     offsetof(BALL_EFFECT_RESOURCE_WIRE, velocity) == 120 &&
     offsetof(BALL_EFFECT_RESOURCE_WIRE, reset_first) == 136 &&
     offsetof(BALL_EFFECT_RESOURCE_WIRE, reset_second) == 144 &&
     offsetof(BALL_EFFECT_RESOURCE_WIRE, reset_third) == 172 &&
     offsetof(BALL_EFFECT_RESOURCE_WIRE, appearance) == 326 &&
     offsetof(BALL_EFFECT_RESOURCE_WIRE, rotation_tail) == 334) ? 1 : -1];

typedef struct BALL_PROFILE
{
    uint32 deflection_scale;
    uint32 power_scale;
    uint32 gravity_step;
    uint32 color_parameters;
    uint32 score_percent;
    uint32 court_half_width;
} BALL_PROFILE;

extern const BALL_PROFILE ball_profiles[3];
extern const uint32 ball_face_colors[3][16];
extern const GEOMETRY_VERTEX ball_vertices[42];
extern const SVECTOR ball_normals[42];
extern const uint8 ball_triangles[16][4];
extern const uint8 ball_quads[32][4];

enum { BALL_PACKET_OFFSET = 0x154 };

typedef struct BALL_RENDER_PACKETS
{
    POLY_G3 model_triangles[2][16];
    POLY_G4 model_quads[2][32];
    POLY_F4 shadow[2][4];
    DR_MODE flash_mode[2];
    POLY_G3 flash[2][4];
    LINE_G2 court_lines[2][8][2];
    POLY_G4 court_quads[2][8];
    DR_MODE court_mode[2];
} BALL_RENDER_PACKETS;

typedef char BALL_RENDER_PACKETS_LAYOUT[
    sizeof(BALL_RENDER_PACKETS) == 0x1464 - BALL_PACKET_OFFSET &&
    offsetof(BALL_RENDER_PACKETS, model_triangles) == 0 &&
    offsetof(BALL_RENDER_PACKETS, model_quads) == 0x4D4 - BALL_PACKET_OFFSET &&
    offsetof(BALL_RENDER_PACKETS, shadow) == 0xDD4 - BALL_PACKET_OFFSET &&
    offsetof(BALL_RENDER_PACKETS, flash_mode) == 0xE94 - BALL_PACKET_OFFSET &&
    offsetof(BALL_RENDER_PACKETS, flash) == 0xEAC - BALL_PACKET_OFFSET &&
    offsetof(BALL_RENDER_PACKETS, court_lines) == 0xF8C - BALL_PACKET_OFFSET &&
    offsetof(BALL_RENDER_PACKETS, court_quads) == 0x120C - BALL_PACKET_OFFSET &&
    offsetof(BALL_RENDER_PACKETS, court_mode) == 0x144C - BALL_PACKET_OFFSET ? 1 : -1];

typedef struct BALL_PARAMETERS
{
    uint16 power_scale;
    uint16 deflection_scale;
    uint16 gravity_step;
    uint16 court_half_width;
    uint16 score_percent;
} BALL_PARAMETERS;

typedef struct BALL_AI_PROJECTION
{
    uint32 actor_forward[BALL_PLAYER_COUNT];
    uint32 ball_forward;
    uint32 ball_y;
    uint32 ball_lateral;
} BALL_AI_PROJECTION;

typedef struct BALL_PLAYER_CONTROL
{
    uint16 heading_offset;
    uint8 speed;
    uint8 first_frame;
    uint8 last_frame;
    uint8 transition_frame;
} BALL_PLAYER_CONTROL;

typedef struct BALL_CONTACT_EVENTS
{
    uint32 impact_side;
    uint8 ball_damage;
} BALL_CONTACT_EVENTS;

typedef struct BALL_ROTATION
{
    uint16 x;
    uint16 y;
    uint16 z;
} BALL_ROTATION;

typedef struct BALL_KINEMATICS
{
    uint32 pos[3];
    uint32 velocity[3];
    uint32 vertical_acceleration;
    uint32 horizontal_speed;
    uint16 heading;
    uint16 homing;
} BALL_KINEMATICS;

typedef struct BALL_DAMAGE_STATE
{
    uint16 accumulated[BALL_PLAYER_COUNT];
    uint16 power;
    uint16 rebound_speed;
} BALL_DAMAGE_STATE;

typedef struct BALL_PARTICIPANTS
{
    uint8 last_hitter;
    uint8 target;
    uint8 rebound_target;
} BALL_PARTICIPANTS;

typedef struct BALL_GAMEPLAY_STATE
{
    uint16 state;
    uint8 contact_ticks;
    uint8 deform_decay;
    uint8 contact_count;
    uint8 repeat_contact;
    uint8 phase_val;
} BALL_GAMEPLAY_STATE;

typedef struct BALL_DEFORMATION
{
    BALL_ROTATION rotation;
    uint16 amount;
} BALL_DEFORMATION;

typedef struct BALL_CONTROL_STATE
{
    BALL_PARAMETERS parameters;
    BALL_AI_PROJECTION proj;
    BALL_PLAYER_CONTROL player[BALL_PLAYER_COUNT];
    uint32 contact_sound_ticks;
    uint8 active_effect_mask;
    BALL_CONTACT_EVENTS events;
    BALL_ROTATION rotation;
    BALL_ROTATION rotation_step;
    BALL_KINEMATICS motion;
    BALL_DAMAGE_STATE damage;
    BALL_PARTICIPANTS participants;
    BALL_GAMEPLAY_STATE gameplay;
    BALL_DEFORMATION deform;
    MATRIX model_matrix;
    MATRIX court_matrix;
    GEOMETRY_VERTEX court_vertices[2][18];
} BALL_CONTROL_STATE;

extern BALL_CONTROL_STATE ball_control;

BALL_EFFECT_RESOURCE_WIRE *ball_shared_resource_fields(void);

void ball_copy_default_matrix(MATRIX *output);
void ball_set_light_matrix(MATRIX *matrix);
void ball_apply_camera_matrix(MATRIX *left, const MATRIX *right);

uint32 ball_draw_selection(void);
uint32 ball_reset_round(void);
void ball_reset_controls(void);
void ball_reset_player_control(uint32 idx);
void ball_update_player_control(const ACTOR_IDENTITY *actor);
void ball_update_ai_proj(void);
uint32 ball_ai_distance(const ACTOR_IDENTITY *actor);
uint32 ball_ai_check_outside(ACTOR_AI_STATE *state);
uint32 ball_ai_check_far_outside(ACTOR_AI_STATE *state);

const uint32 *ball_get_pos(void);

void ball_update_gameplay(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 incoming_col);

uint32 ball_draw_model(uint32 owner);
uint32 ball_draw_court(uint32 first, uint32 second, uint32 owner);

uint32 ball_legacy_arena_base(void);
uint32 ball_init_match_round(void);
uint32 ball_update_pause_prompt(uint32 side);
uint32 ball_prepare_match_opponent(MATCH_SESSION *owner);
uint32 ball_finish_match(MATCH_SESSION *owner);
uint32 ball_hud_prompt_kind(MATCH_SESSION *context, uint32 actor_idx);
uint32 ball_draw_selection_panel(uint32 *ordering, uint32 packet);
uint32 ball_update_selection(void);
uint32 ball_init_selection_view(void);

#endif

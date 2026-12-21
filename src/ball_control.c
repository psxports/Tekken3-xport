#include <string.h>

#include "render_scratch.h"
#include "ball_control.h"
#include "game_functions.h"

static const uint8 ball_mode_text_800b0638[9] = "BEGINNER";
static const uint8 ball_mode_text_800b062c[11] = "BEACH BALL";
static const uint8 ball_mode_text_800b0624[7] = "EXPERT";
static const uint8 ball_mode_text_800b0618[9] = "GUM BALL";
static const uint8 ball_mode_text_800b0608[13] = "GRAND MASTER";
static const uint8 ball_mode_text_800b05fc[10] = "IRON BALL";
static const uint8 *const ball_selection_titles[3][2] = {
    {ball_mode_text_800b0638, ball_mode_text_800b062c},
    {ball_mode_text_800b0624, ball_mode_text_800b0618},
    {ball_mode_text_800b0608, ball_mode_text_800b05fc},
};
static const uint8 ball_mode_text_800b0644[12] = "BALL DAMAGE";
static const uint8 ball_mode_text_800b0650[12] = "%3d%f%H%V%%";

BALL_CONTROL_STATE ball_control;

BALL_EFFECT_RESOURCE_WIRE *ball_shared_resource_fields(void)
{
    XASSERT(work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL && work_memory.mode_state.data != NULL && work_memory.mode_state.size >= sizeof(BALL_EFFECT_RESOURCE_WIRE));
    return (BALL_EFFECT_RESOURCE_WIRE *)work_memory.mode_state.data;
}

const GEOMETRY_VERTEX ball_vertices[42] = {
    {
     {0xFE800000, 0x00000000},
     },
    {
     {0x01800000, 0x00000000},
     },
    {
     {0xFEB30000, 0x000000BF},
     },
    {
     {0xFEB30087, 0x00000087},
     },
    {
     {0xFEB300BF, 0x00000000},
     },
    {
     {0xFEB30087, 0x0000FF78},
     },
    {
     {0xFEB30000, 0x0000FF41},
     },
    {
     {0xFEB3FF78, 0x0000FF78},
     },
    {
     {0xFEB3FF41, 0x00000000},
     },
    {
     {0xFEB3FF78, 0x00000087},
     },
    {
     {0xFF3F0000, 0x0000014C},
     },
    {
     {0xFF3F00EA, 0x000000EA},
     },
    {
     {0xFF3F014C, 0x00000000},
     },
    {
     {0xFF3F00EA, 0x0000FF15},
     },
    {
     {0xFF3F0000, 0x0000FEB4},
     },
    {
     {0xFF3FFF15, 0x0000FF15},
     },
    {
     {0xFF3FFEB4, 0x00000000},
     },
    {
     {0xFF3FFF15, 0x000000EA},
     },
    {
     {0xFFFF0000, 0x00000180},
     },
    {
     {0xFFFF010F, 0x0000010F},
     },
    {
     {0xFFFF0180, 0x00000000},
     },
    {
     {0xFFFF010F, 0x0000FEF0},
     },
    {
     {0xFFFF0000, 0x0000FE80},
     },
    {
     {0xFFFFFEF0, 0x0000FEF0},
     },
    {
     {0xFFFFFE80, 0x00000000},
     },
    {
     {0xFFFFFEF0, 0x0000010F},
     },
    {
     {0x00BF0000, 0x0000014C},
     },
    {
     {0x00BF00EA, 0x000000EA},
     },
    {
     {0x00BF014C, 0x00000000},
     },
    {
     {0x00BF00EA, 0x0000FF15},
     },
    {
     {0x00BF0000, 0x0000FEB4},
     },
    {
     {0x00BFFF15, 0x0000FF15},
     },
    {
     {0x00BFFEB4, 0x00000000},
     },
    {
     {0x00BFFF15, 0x000000EA},
     },
    {
     {0x014C0000, 0x000000C0},
     },
    {
     {0x014C0087, 0x00000087},
     },
    {
     {0x014C00C0, 0x00000000},
     },
    {
     {0x014C0087, 0x0000FF78},
     },
    {
     {0x014C0000, 0x0000FF40},
     },
    {
     {0x014CFF78, 0x0000FF78},
     },
    {
     {0x014CFF40, 0x00000000},
     },
    {
     {0x014CFF78, 0x00000087},
     },
};

const SVECTOR ball_normals[42] = {
    {0,     -4095, 0,     0},
    {0,     4095,  0,     0},
    {0,     -3548, 2046,  0},
    {1446,  -3548, 1446,  0},
    {2046,  -3548, 0,     0},
    {1446,  -3548, -1447, 0},
    {0,     -3548, -2046, 0},
    {-1447, -3548, -1447, 0},
    {-2046, -3548, 0,     0},
    {-1447, -3548, 1446,  0},
    {0,     -2051, 3544,  0},
    {2506,  -2052, 2506,  0},
    {3544,  -2051, 0,     0},
    {2506,  -2052, -2507, 0},
    {0,     -2051, -3544, 0},
    {-2506, -2051, -2506, 0},
    {-3544, -2051, 0,     0},
    {-2507, -2052, 2506,  0},
    {0,     -5,    4095,  0},
    {2896,  -6,    2896,  0},
    {4095,  -5,    0,     0},
    {2896,  -6,    -2896, 0},
    {0,     -5,    -4095, 0},
    {-2896, -6,    -2896, 0},
    {-4095, -5,    0,     0},
    {-2896, -6,    2896,  0},
    {0,     2041,  3551,  0},
    {2510,  2041,  2510,  0},
    {3551,  2041,  0,     0},
    {2510,  2041,  -2511, 0},
    {0,     2041,  -3551, 0},
    {-2511, 2041,  -2511, 0},
    {-3551, 2041,  0,     0},
    {-2511, 2041,  2510,  0},
    {0,     3542,  2057,  0},
    {1454,  3542,  1454,  0},
    {2057,  3542,  0,     0},
    {1454,  3542,  -1455, 0},
    {0,     3542,  -2057, 0},
    {-1454, 3541,  -1454, 0},
    {-2057, 3542,  0,     0},
    {-1455, 3542,  1454,  0},
};

const uint8 ball_triangles[16][4] = {
    {0, 3,  2,  0},
    {0, 4,  3,  0},
    {0, 5,  4,  0},
    {0, 6,  5,  0},
    {0, 7,  6,  0},
    {0, 8,  7,  0},
    {0, 9,  8,  0},
    {0, 2,  9,  0},
    {1, 34, 35, 0},
    {1, 35, 36, 0},
    {1, 36, 37, 0},
    {1, 37, 38, 0},
    {1, 38, 39, 0},
    {1, 39, 40, 0},
    {1, 40, 41, 0},
    {1, 41, 34, 0},
};

const uint8 ball_quads[32][4] = {
    {2,  3,  10, 11},
    {3,  4,  11, 12},
    {4,  5,  12, 13},
    {5,  6,  13, 14},
    {6,  7,  14, 15},
    {7,  8,  15, 16},
    {8,  9,  16, 17},
    {9,  2,  17, 10},
    {10, 11, 18, 19},
    {11, 12, 19, 20},
    {12, 13, 20, 21},
    {13, 14, 21, 22},
    {14, 15, 22, 23},
    {15, 16, 23, 24},
    {16, 17, 24, 25},
    {17, 10, 25, 18},
    {18, 19, 26, 27},
    {19, 20, 27, 28},
    {20, 21, 28, 29},
    {21, 22, 29, 30},
    {22, 23, 30, 31},
    {23, 24, 31, 32},
    {24, 25, 32, 33},
    {25, 18, 33, 26},
    {26, 27, 34, 35},
    {27, 28, 35, 36},
    {28, 29, 36, 37},
    {29, 30, 37, 38},
    {30, 31, 38, 39},
    {31, 32, 39, 40},
    {32, 33, 40, 41},
    {33, 26, 41, 34},
};

const BALL_PROFILE ball_profiles[3] = {
    {0x00000160, 0x00000180, 0x00000200, 0x70707000, 0x0000003C, 0x00000900},
    {0x000001C0, 0x00000170, 0x00000200, 0x70707001, 0x00000050, 0x00000780},
    {0x00000220, 0x00000160, 0x000002AA, 0x10101001, 0x00000064, 0x00000600},
};

const uint32 ball_face_colors[3][16] = {
    {0x30FD6500, 0x30D9C93B, 0x3000A900, 0x3065EC7C, 0x306AFFFD, 0x3038B1FF, 0x303A00FF, 0x30CB85FF, 0x38FD6500, 0x38D9C93B, 0x3800A900, 0x3865EC7C, 0x386AFFFD, 0x3838B1FF, 0x383A00FF, 0x38CB85FF},
    {0x306E7A75, 0x30210000, 0x30EBFFFF, 0x300000D9, 0x306E7A75, 0x30210000, 0x30EBFFFF, 0x300000D9, 0x386E7A75, 0x38210000, 0x38EBFFFF, 0x380000D9, 0x386E7A75, 0x38210000, 0x38EBFFFF, 0x380000D9},
    {0x30802020, 0x30802020, 0x30802020, 0x30802020, 0x30802020, 0x30802020, 0x30802020, 0x30802020, 0x38802020, 0x38802020, 0x38802020, 0x38802020, 0x38802020, 0x38802020, 0x38802020, 0x38802020},
};

static const sint16 ball_trail_offsets[4][3] = {
    {0,    128,  0},
    {128,  0,    0},
    {-128, 0,    0},
    {0,    -128, 0},
};

void ball_copy_default_matrix(MATRIX *output)
{
    FUNCTION_MARKER(0x8003C200, "SLUS_004.02");
    memcpy(output, psx_identity_rotation_words, sizeof(psx_identity_rotation_words));
    output->t[0] = psx_identity_matrix.t[0];
    output->t[1] = psx_identity_matrix.t[1];
    output->t[2] = psx_identity_matrix.t[2];
}

void ball_set_light_matrix(MATRIX *matrix)
{
    MATRIX *lighting;
    MATRIX *scratch;
    FUNCTION_MARKER(0x80037814, "SLUS_004.02");
    lighting = actor_render_get_light_matrix();
    scratch = &render_workspace.offset20.pose.sdk;
    MulMatrix0(lighting, matrix, scratch);
    SetLightMatrix(scratch);
    return;
}

void ball_apply_camera_matrix(MATRIX *left, const MATRIX *right)
{
    FUNCTION_MARKER(0x8003785C, "SLUS_004.02");
    actor_render_set_composed_gte_matrix(left, right);
    return;
}

void ball_reset_player_control(uint32 idx)
{
    BALL_PLAYER_CONTROL *control;

    FUNCTION_MARKER(0x800B065C, "SLUS_004.02-BNS-logical-03");
    control = &ball_control.player[idx];
    control->heading_offset = (uint16)0;
    control->speed = (uint8)0;
    control->first_frame = (uint8)0;
    control->last_frame = (uint8)0;
    control->transition_frame = (uint8)0;
    return;
}

void ball_update_player_control(const ACTOR_IDENTITY *actor)
{
    uint32 idx;
    BALL_PLAYER_CONTROL *control;

    FUNCTION_MARKER(0x800B068C, "SLUS_004.02-BNS-logical-03");
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    idx = actor->side;
    control = &ball_control.player[idx];
    control->heading_offset = (uint16)0;
    control->speed = (uint8)0;
    control->first_frame = (uint8)0;
    control->last_frame = (uint8)0;
    control->transition_frame = (uint8)0;
    switch (motion_control_actor->action)
    {
        case 0x18:
        case 0x1A:
            control->heading_offset = (uint16)0x8000;
            control->speed = (uint8)30;
            control->first_frame = (uint8)3;
            control->last_frame = (uint8)9;
            return;
        case 0x1E:
        case 0x20:
            control->heading_offset = (uint16)0x8000;
            control->speed = (uint8)150;
            control->first_frame = (uint8)5;
            control->last_frame = (uint8)12;
            control->transition_frame = (uint8)18;
            return;
        case 0x1F:
        case 0x21:
            control->transition_frame = (uint8)18;
            return;
        case 0x19:
        case 0x1B:
        case 0x1C:
        case 0x1D:
            return;
        default:
            return;
    }
}

void ball_update_ai_proj(void)
{
    const uint32 *third;
    uint32 left_z;
    uint32 right_z;
    uint32 left_x;
    uint32 right_x;
    uint32 third_z;
    uint32 third_x;
    uint32 delta_x;
    uint32 delta_z;
    uint32 angle;
    uint32 c;
    uint32 s;
    uint32 offset;
    uint32 first;
    uint32 second;
    uint32 third_forward;
    uint32 third_side;
    FUNCTION_MARKER(0x800B4494, "SLUS_004.02-BNS-logical-03");
    third = ball_get_pos();
    left_z = actor_pose_root[0].word[7];
    right_z = actor_pose_root[1].word[7];
    left_x = actor_pose_root[0].word[5];
    right_x = actor_pose_root[1].word[5];
    third_z = third[2];
    third_x = third[0];
    delta_x = right_x - left_x;
    delta_z = right_z - left_z;
    angle = geometry_dir_angle12(delta_x, delta_z);
    offset = camera_divide(delta_z * left_x, delta_x);
    angle = (0 - (uint32)(sint16)angle) & 0xFFF;
    c = rcos(angle);
    s = rsin(angle);
    offset = left_z - offset;
    left_z -= offset;
    right_z -= offset;
    third_z -= offset;
    first = camera_divide(left_x * c - left_z * s, 4096);
    second = camera_divide(right_x * c - right_z * s, 4096);
    third_forward = camera_divide(third_x * c - third_z * s, 4096);
    third_side = camera_divide(third_x * s + third_z * c, 4096);
    ball_control.proj.actor_forward[0] = (first);
    ball_control.proj.actor_forward[1] = (second);
    ball_control.proj.ball_forward = (third_forward);
    ball_control.proj.ball_lateral = (third_side);
    ball_control.proj.ball_y = (third[1]);
    return;
}

uint32 ball_ai_distance(const ACTOR_IDENTITY *actor)
{
    uint32 side;
    uint32 forward;
    uint32 difference;
    uint32 lateral;
    FUNCTION_MARKER(0x800B4644, "SLUS_004.02-BNS-logical-03");
    const ACTOR_IDENTITY *identity_actor = actor;
    side = identity_actor->side;
    forward = ball_control.proj.ball_forward;
    difference = ball_control.proj.actor_forward[side] - forward;
    lateral = ball_control.proj.ball_lateral;
    return geometry_integer_sqrt(difference * difference + lateral * lateral);
}

uint32 ball_ai_check_outside(ACTOR_AI_STATE *state)
{
    uint32 side;
    uint32 third;
    uint32 boundary;
    uint32 outside;
    FUNCTION_MARKER(0x800B46A0, "SLUS_004.02-BNS-logical-03");
    side = state->owner;
    third = ball_control.proj.ball_forward;
    boundary = ball_control.proj.actor_forward[side ? 1 : 0];
    outside = side ? (sint32)boundary < (sint32)third : (sint32)third < (sint32)boundary;
    if (!outside)
        return 0;
    actor_ai_load_default_sequence(state);
    return 1;
}

uint32 ball_ai_check_far_outside(ACTOR_AI_STATE *state)
{
    uint32 boundary;
    uint32 third;
    FUNCTION_MARKER(0x800B4720, "SLUS_004.02-BNS-logical-03");
    if (!state->owner)
    {
        boundary = ball_control.proj.actor_forward[0];
        third = ball_control.proj.ball_forward;
        if ((sint32)boundary >= (sint32)third)
            return 0;
        return (sint32)(boundary + 2000) < (sint32)third;
    }
    boundary = ball_control.proj.actor_forward[1];
    third = ball_control.proj.ball_forward;
    if ((sint32)third >= (sint32)boundary)
        return 0;
    return (sint32)(boundary - 2000) < (sint32)third;
}

static void ball_accumulate_damage(const ACTOR_IDENTITY *actor, uint8 *text)
{
    const ACTOR_IDENTITY *identity_actor = actor;
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    uint32 power = (sint16)motion_playback_actor->power;
    uint32 scale = (sint16)ball_control.parameters.score_percent;
    uint32 product = power * scale;
    uint16 *side_damage = &ball_control.damage.accumulated[(uint32)identity_actor->side];
    uint32 val = *side_damage;
    uint32 score = ((sint32)product / 100);
    uint32 prev;
    uint32 style;
    val += score;
    *side_damage = (val);
    ball_control.damage.power = (uint16)(val);
    ball_message_format_score(score, text);
    prev = ball_control.participants.last_hitter;
    ball_control.motion.homing = (uint16)(1);
    style = prev ? 5 : 2;
    ball_message_emit(text, ball_control.motion.pos, style, 1, 30);
}

static void ball_update_initial_trail(void)
{
    uint32 row = 0;
    uint32 y;
    uint32 z;
    uint32 pos;
    sint32 delta;
    FUNCTION_MARKER(0x800B114C, "SLUS_004.02-BNS-logical-03");
    while (row < 4)
    {
        actor_contact_state.ball_trail[row].p[0].x = ((uint32)actor_contact_state.ball_trail[row].p[1].x);
        y = actor_contact_state.ball_trail[row].p[1].y;
        z = actor_contact_state.ball_trail[row].p[1].z;
        actor_contact_state.ball_trail[row].p[0].y = (y);
        actor_contact_state.ball_trail[row].p[0].z = (z);
        delta = ball_trail_offsets[row][0];
        pos = ball_control.motion.pos[0];
        actor_contact_state.ball_trail[row].p[1].x = (pos + (uint32)delta);
        delta = ball_trail_offsets[row][1];
        pos = ball_control.motion.pos[1];
        actor_contact_state.ball_trail[row].p[1].y = (pos + (uint32)delta);
        delta = ball_trail_offsets[row][2];
        pos = ball_control.motion.pos[2];
        actor_contact_state.ball_trail[row].p[1].z = (pos + (uint32)delta);
        ++row;
    }
    return;
}

static void ball_update_trail(void)
{
    uint32 row = 0;
    uint32 val;
    uint32 other;
    uint32 delta;
    while (row < 4)
    {
        val = (uint32)actor_contact_state.ball_trail[row].p[1].x;
        actor_contact_state.ball_trail[row].p[0].x = (sint32)(val);
        val = (uint32)actor_contact_state.ball_trail[row].p[1].y;
        other = (uint32)actor_contact_state.ball_trail[row].p[1].z;
        actor_contact_state.ball_trail[row].p[0].y = (sint32)(val);
        actor_contact_state.ball_trail[row].p[0].z = (sint32)(other);
        delta = (uint32)ball_trail_offsets[row][0];
        val = ball_control.motion.pos[0];
        actor_contact_state.ball_trail[row].p[1].x = (sint32)(val + delta);
        delta = (uint32)ball_trail_offsets[row][1];
        val = ball_control.motion.pos[1];
        actor_contact_state.ball_trail[row].p[1].y = (sint32)(val + delta);
        delta = (uint32)ball_trail_offsets[row][2];
        val = ball_control.motion.pos[2];
        actor_contact_state.ball_trail[row].p[1].z = (sint32)(val + delta);
        ++row;
    }
}

static uint32 ball_align_deform(BALL_ROTATION *angles, const VECTOR *vector)
{
    uint32 x;
    uint32 other;
    uint32 val;
    FUNCTION_MARKER(0x800B2C50, "SLUS_004.02-BNS-logical-03");
    angles->x = (uint16)0;
    x = vector->vx;
    other = vector->vz;
    val = geometry_dir_angle12(x, other);
    angles->y = (uint16)val;
    x = vector->vx;
    other = vector->vy;
    if ((sint32)x > 0)
    {
        val = geometry_dir_angle12(x, other);
    }
    else
    {
        val = 0 - geometry_dir_angle12(x, other);
    }
    angles->z = (uint16)val;
    return val;
}

static uint32 ball_step_simulation(const ACTOR_IDENTITY *first_actor, const ACTOR_IDENTITY *second_actor, const uint32 *const *vertices, uint32 initial_col)
{
    VECTOR col_vector;
    uint8 number_text[16];
    uint32 col = initial_col;
    uint32 captured_mode;
    uint32 val;
    uint32 other;
    uint32 third;
    uint32 fourth;
    uint32 result;
    uint32 x;
    uint32 z;
    const uint32 *left;
    const uint32 *right;
    const uint32 *target_pos;
    uint32 delta_x;
    uint32 delta_z;
    uint32 angle;
    uint32 speed;
    uint32 target_x;
    uint32 target_z;
    const ACTOR_IDENTITY *target;
    uint32 target_slot;
    uint32 product;
    uint32 frames;
    uint32 vertical;
    uint32 height;
    const ACTOR_IDENTITY *hit_actor;
    const ACTOR_IDENTITY *other_actor;
    uint32 strike_power;
    uint32 special_hit;
    sint32 state;

    FUNCTION_MARKER(0x800B11DC, "SLUS_004.02-BNS-logical-03");
    const ACTOR_COMBAT_STATE *combat_second_actor = &actor_combat[(uint32)(second_actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_first_actor = &actor_combat[(uint32)(first_actor - actor_identity)];
    ACTOR_HEALTH_STATE *target_health;
    ACTOR_HEALTH_STATE *hit_health;
    val = ball_control.gameplay.contact_ticks;
    captured_mode = match_control.session.variant.result.totals.byte[1];
    other = val ? ball_control.gameplay.repeat_contact : 0;
    state = (sint16)ball_control.gameplay.state;
    ball_control.gameplay.repeat_contact = (uint8)other;
    ball_control.events.ball_damage = (uint8)0;
    ball_control.events.impact_side = (0);
    switch (state)
    {
        case 0:
            val = ball_control.gameplay.phase_val - 1;
            ball_control.gameplay.phase_val = (uint8)val;
            result = val & 255;
            if (result)
                return result;
            ball_control.gameplay.state = (uint16)8;
            ball_control.gameplay.phase_val = (uint8)32;
            return sound_play_effect(0, 0x4CE8, 0);
        case 1:
        case 8:
            val = ball_control.gameplay.phase_val - 1;
            ball_control.gameplay.phase_val = (uint8)val;
            if (val & 255)
                return 8;
            state = (sint16)ball_control.gameplay.state;
            ball_control.gameplay.state = (uint16)(state == 8 ? 9 : 2);
            ball_control.motion.horizontal_speed = (0);
            ball_control.gameplay.contact_ticks = (uint8)0;
            ball_control.motion.heading = (uint16)0;
            ball_control.motion.homing = (uint16)0;
            left = vertices[0];
            right = vertices[1];
            x = left[0];
            other = right[0];
            if ((sint32)x > 0)
                x = 0;
            if ((sint32)other < 0)
                other = 0;
            val = right[2];
            z = left[2];
            delta_x = other - x;
            delta_z = val - z;
            if (delta_x)
            {
                val = ball_control.motion.pos[0];
                product = (val - x) * delta_z;
                result = z + camera_divide(product, delta_x);
                ball_control.motion.pos[2] = (result);
            }
            else
            {
                result = x + camera_divide(delta_x, delta_z);
                ball_control.motion.pos[0] = (result);
            }
            return result;
        case 6:
            val = ball_control.gameplay.phase_val;
            ball_control.damage.power = (uint16)0;
            ball_control.gameplay.contact_count = (uint8)0;
            --val;
            ball_control.gameplay.phase_val = (uint8)val;
            result = val & 255;
            if (result)
                return result;
            ball_control.gameplay.state = (uint16)1;
            ball_control.gameplay.phase_val = (uint8)32;
            ball_control.motion.pos[0] = (0);
            ball_control.motion.pos[1] = ((uint32)-0xE40);
            left = vertices[0];
            right = vertices[1];
            val = left[2];
            other = right[2];
            third = ball_control.parameters.gravity_step;
            if (work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL)
                ball_shared_resource_fields()->reset_second = 0;
            if (work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL)
                ball_shared_resource_fields()->reset_first = 0;
            ball_control.motion.velocity[2] = (0);
            ball_control.motion.velocity[1] = (0);
            ball_control.motion.velocity[0] = (0);
            ball_control.rotation_step.z = (uint16)0;
            ball_control.rotation_step.y = (uint16)0;
            ball_control.rotation_step.x = (uint16)0;
            third = (((sint16)third) >> 1);
            ball_control.motion.vertical_acceleration = (third);
            ball_control.motion.pos[2] = ((uint32)((sint32)(val + other) >> 1));
            ball_update_trail();
            ball_update_trail();
            result = round_state.finish_result;
            if (result)
                return result;
            return sound_play_effect(0, 0x4CE9, 0);
        case 7:
            val = ball_control.gameplay.phase_val;
            ball_control.damage.power = (uint16)0;
            ball_control.gameplay.contact_count = (uint8)0;
            --val;
            ball_control.gameplay.phase_val = (uint8)val;
            if (val & 255)
                return 6;
            ball_control.gameplay.state = (uint16)6;
            ball_control.gameplay.phase_val = (uint8)16;
            return 16;
        default:
            state = (sint16)ball_control.gameplay.state;
            if (state == 4)
            {
                if ((sint32)ball_control.motion.pos[1] >= -0x1400)
                    goto contact_and_floor;
                val = (uint32)(sint16)ball_control.damage.rebound_speed << 1;
                ball_control.motion.pos[1] = ((uint32)-0x1400);
                other = (sint16)ball_control.parameters.gravity_step;
                third = ball_control.participants.rebound_target;
                ball_control.gameplay.state = (uint16)2;
                fourth = (sint16)ball_control.damage.rebound_speed;
                ball_control.motion.vertical_acceleration = (other);
                ball_control.participants.target = (uint8)third;
                ball_control.motion.horizontal_speed = (fourth);
                ball_control.motion.velocity[1] = ((uint32)((sint32)val / 3) + 0x1000);
                goto motion;
            }
            if ((sint32)ball_control.motion.pos[1] >= -0x2000)
                goto contact_and_floor;
            other = (sint16)ball_control.parameters.gravity_step;
            ball_control.motion.pos[1] = ((uint32)-0x2000);
            ball_control.motion.velocity[1] = (0);
            ball_control.motion.vertical_acceleration = (other);
            goto motion;
    }

contact_and_floor:
    val = ball_control.motion.pos[1];
    if ((sint32)val < -0x180)
    {
        val = ball_control.motion.pos[0];
        if ((sint32)val < 0)
            val = 0 - val;
        if ((sint32)val <= 0x2800)
            goto settle_and_contact;
    }
    other = (sint16)ball_control.parameters.gravity_step;
    val = ball_control.motion.velocity[1];
    ball_control.motion.pos[1] = ((uint32)-0x180);
    ball_control.motion.vertical_acceleration = (other);
    if ((sint32)val > 0xD00)
        sound_play_effect(0, 0x4E6E, 0);
    if (captured_mode == 2)
    {
        val = ball_control.motion.velocity[1];
        if ((sint32)val > 0x3000)
            camera_start_shake(1);
        else if ((sint32)val > 0x1800)
            camera_start_shake(0);
    }
    val = ball_control.motion.pos[0];
    other = (sint16)ball_control.parameters.court_half_width;
    if ((sint32)val < 0)
        val = 0 - val;
    if ((sint32)other < (sint32)val)
    {
        val = round_state.finish_result;
        ball_control.motion.velocity[1] = (0);
        ball_control.motion.horizontal_speed = (0);
        if (val)
            goto reset_wait;
        if ((sint16)ball_control.gameplay.state == 5)
            goto reset_wait;
        val = ball_control.motion.pos[0];
        uint16 *missed_damage = (sint32)val < 0 ? &ball_control.damage.accumulated[0] : &ball_control.damage.accumulated[1];
        *missed_damage = 0;
        val = ball_control.motion.pos[0];
        target = (sint32)val < 0 ? first_actor : second_actor;
        target_health = &actor_health[(uint32)(target - actor_identity)];
        val = target_health->cur;
        other = (uint32)(target - actor_identity);
        val += 0xFFE20000;
        target_health->cur = (val);
        actor_routing[(uint32)(target - actor_identity)].reaction_peer = (uint8)((other + 1) & 1);
        if ((sint32)val < 0)
            target_health->cur = (0);
        ball_control.gameplay.state = (uint16)7;
        ball_control.gameplay.phase_val = (uint8)5;
        val = round_state.flagged_actor_count;
        other = val ? 0 : (uint32)(target - actor_identity) + 1;
        val = ball_control.motion.pos[0];
        actor_pose_root[2].word[5] = (val);
        val = ball_control.motion.pos[2];
        ball_control.events.impact_side = (other);
        actor_pose_root[2].word[7] = (val);
        goto motion;
    }
    val = ball_control.motion.velocity[1];
    ball_control.gameplay.state = (uint16)2;
    other = ball_control.rotation_step.x;
    third = ball_control.rotation_step.y;
    val = ((sint32)(0 - val) >> 1);
    ball_control.motion.velocity[1] = (val);
    fourth = ball_control.rotation_step.z;
    ball_control.rotation_step.x = (uint16)((uint32)(((sint16)other) >> 1));
    ball_control.rotation_step.y = (uint16)((uint32)(((sint16)third) >> 1));
    ball_control.rotation_step.z = (uint16)((uint32)(((sint16)fourth) >> 1));

settle_and_contact:
    if ((sint32)ball_control.motion.pos[1] < -0x189)
    {
        force_ball.shared.settle_ticks = (0);
    }
    else
    {
        val = force_ball.shared.settle_ticks + 1;
        force_ball.shared.settle_ticks = (val);
        if ((sint32)val >= 600)
            goto reset_wait;
    }
    if (!(sint16)ball_control.motion.homing)
    {
        val = ball_control.motion.horizontal_speed - 0x20;
        ball_control.motion.horizontal_speed = (val);
        if ((sint32)val < 0)
            ball_control.motion.horizontal_speed = (0);
    }
    val = ball_control.gameplay.contact_ticks;
    if (val)
    {
        ball_control.gameplay.contact_ticks = (uint8)(val - 1);
        goto motion;
    }
    val = ball_control.motion.pos[0];
    other = ball_control.motion.pos[1];
    third = ball_control.motion.pos[2];
    actor_contact_state.ball_sphere.pos.x = val;
    actor_contact_state.ball_sphere.pos.y = other;
    actor_contact_state.ball_sphere.pos.z = third;
    col = actor_contact_test_sphere(first_actor, second_actor, &actor_contact_state.ball_sphere, &col_vector);
    if (!(col & 7))
        goto missed_contact;
    other_actor = (col & 2) ? second_actor : first_actor;
    hit_actor = (col & 2) ? first_actor : second_actor;
    hit_health = &actor_health[(uint32)(hit_actor - actor_identity)];
    if (actor_motion.control[(uint32)(hit_actor - actor_identity)].attack_seen[2])
        goto motion;
    pad_queue_animation_rumble(((sint16)actor_identity[(uint32)(hit_actor - actor_identity)].side), 5);
    if (work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL)
        ball_shared_resource_fields()->reset_third = 0;
    ball_control.participants.last_hitter = (uint8)((uint32)(hit_actor - actor_identity));
    ball_control.participants.target = (uint8)((uint32)(other_actor - actor_identity));
    ball_control.motion.homing = (uint16)0;
    actor_clone_ball_state(hit_actor, hit_health);
    actor_combat[2].counter_window_ticks = (uint16)1;
    actor_motion.playback[2].attack_mask = (uint16)0xFFFF;
    actor_combat[2].reaction_locked = (uint8)1;
    actor_motion.control[(uint32)(hit_actor - actor_identity)].attack_seen[2] = (uint8)1;
    actor_motion.control[(uint32)(hit_actor - actor_identity)].attack_registered = (uint8)1;
    actor_combat[(uint32)(hit_actor - actor_identity)].attack_connected = (uint8)1;
    actor_routing[(uint32)(hit_actor - actor_identity)].connected_peer = (uint8)2;
    ball_control.gameplay.contact_ticks = (uint8)5;
    val = (uint32)(other_actor - actor_identity);
    x = ball_control.motion.pos[0];
    target_pos = vertices[val];
    z = ball_control.motion.pos[2];
    target_x = target_pos[0];
    target_z = target_pos[2];
    result = geometry_dir_angle12(target_x - x, target_z - z);
    ball_control.motion.heading = (uint16)result;
    ball_align_deform(&ball_control.deform.rotation, &col_vector);
    val = actor_motion.playback[(uint32)(hit_actor - actor_identity)].power;
    ball_control.gameplay.deform_decay = (uint8)1;
    ball_control.deform.amount = (uint16)((val << 3) + 0x140);
    if ((col & 3) == 3)
    {
        val = (sint16)ball_control.parameters.gravity_step;
        ball_control.damage.power = (uint16)0;
        ball_control.motion.horizontal_speed = (0);
        ball_control.gameplay.state = (uint16)2;
        ball_control.motion.velocity[1] = ((0 - val) * 37);
        ball_control.motion.vertical_acceleration = (val);
        goto motion;
    }
    if ((sint16)actor_identity[(uint32)(hit_actor - actor_identity)].motion_character == 4)
    {
        val = actor_motion.playback[(uint32)(hit_actor - actor_identity)].attack_mask;
        if ((val == 0x607 || val == 0x706) && !(col & 8) && (sint16)actor_motion.control[(uint32)(hit_actor - actor_identity)].action != 0x181)
        {
            val = (uint32)(other_actor - actor_identity);
            val = (uint32)(sint16)ball_control.damage.accumulated[val] << 16;
            other = hit_health->cur - val;
            hit_health->cur = (other);
            if ((sint32)other < 0)
                hit_health->cur = (0);
            ball_control.damage.accumulated[1] = (uint16)0;
            ball_control.damage.accumulated[0] = (uint16)0;
            ball_control.gameplay.state = (uint16)7;
            ball_control.gameplay.phase_val = (uint8)5;
            val = (uint32)(hit_actor - actor_identity);
            ball_control.events.impact_side = (val + 1);
            goto motion;
        }
    }
    val = (sint16)actor_motion.playback[(uint32)(hit_actor - actor_identity)].power;
    other = actor_motion.playback[(uint32)(hit_actor - actor_identity)].power;
    if (!val)
    {
        if ((sint16)ball_control.damage.power > 0)
        {
            val = ball_control.parameters.deflection_scale;
            other = (sint16)ball_control.parameters.gravity_step;
            product = val * 5;
            ball_control.gameplay.state = (uint16)3;
            val = (uint16)ball_control.motion.horizontal_speed;
            third = ball_control.motion.horizontal_speed;
            ball_control.motion.velocity[1] = ((0 - other) * 37);
            ball_control.motion.vertical_acceleration = (other);
            speed = ((sint32)third >> 2);
            ball_control.damage.rebound_speed = (uint16)(val + product);
            val = (sint16)actor_motion.playback[(uint32)(hit_actor - actor_identity)].power;
            other = (sint16)ball_control.parameters.power_scale;
            product = (val + 8) * other;
            x = ball_control.motion.pos[0];
            val = (sint32)x < 0 ? product - x : product + x;
            val -= speed;
            ball_control.motion.horizontal_speed = (val);
            if ((sint32)val < 0)
                ball_control.motion.horizontal_speed = (0);
            val = ball_control.gameplay.contact_ticks;
            ball_control.damage.power = (uint16)0;
            ball_control.gameplay.contact_ticks = (uint8)(val + 2);
            ball_message_emit(ball_message_alert, ball_control.motion.pos, 1, 1, 30);
            sound_play_effect(0, 0x7082, 0);
            goto motion;
        }
        other = (sint16)ball_control.parameters.gravity_step;
        val = ball_control.motion.horizontal_speed;
        ball_control.motion.vertical_acceleration = (other);
        ball_control.motion.velocity[1] = ((0 - other) * 37);
        other = (sint16)actor_motion.playback[(uint32)(hit_actor - actor_identity)].power;
        speed = ((sint32)val >> 2);
        third = (sint16)ball_control.parameters.power_scale;
        product = (other + 10) * third;
        x = ball_control.motion.pos[0];
        val = (sint32)x < 0 ? product - x : product + x;
        val -= speed;
        ball_control.motion.horizontal_speed = (val);
        if ((sint32)val < 0)
            ball_control.motion.horizontal_speed = (0);
        ball_control.damage.power = (uint16)0;
        ball_control.gameplay.state = (uint16)2;
        goto motion;
    }
    val = actor_motion.playback[(uint32)(hit_actor - actor_identity)].attack_mask;
    if (val == 0x607 || val == 0x706)
    {
        ball_control.motion.homing = (uint16)1;
        val = (sint16)actor_identity[(uint32)(hit_actor - actor_identity)].side;
        other = (sint16)ball_control.parameters.deflection_scale;
        height = ball_control.motion.pos[1];
        third = ball_control.damage.accumulated[val];
        fourth = ball_control.parameters.gravity_step;
        ball_control.motion.horizontal_speed = (other * 60);
        ball_control.motion.vertical_acceleration = ((uint32)((sint32)(sint16)fourth >> 2));
        ball_control.damage.power = (uint16)third;
        val = (uint32)(other_actor - actor_identity);
        target_pos = vertices[val];
        val = target_pos[2];
        ball_control.gameplay.state = (uint16)2;
        other = actor_contact_state.first_actor_distance;
        ball_control.motion.velocity[1] = (val - (height << 1) - other);
        ball_message_emit(ball_message_alert, ball_control.motion.pos, 2, 1, 30);
        goto motion;
    }
    special_hit = actor_combat[(uint32)(hit_actor - actor_identity)].airborne;
    if (special_hit)
    {
        val = (sint16)ball_control.damage.power;
        strike_power = other + 15;
        if (val)
        {
            val = ball_control.gameplay.contact_count;
            ball_control.gameplay.repeat_contact = (uint8)1;
            ball_control.gameplay.contact_count = (uint8)(val + 1);
        }
        ball_accumulate_damage(hit_actor, number_text);
        goto powered_response;
    }
    val = actor_motion.playback[(uint32)(hit_actor - actor_identity)].attack_mask;
    if (val == 0x31F || val == 0x217)
    {
        other = actor_motion.playback[(uint32)(hit_actor - actor_identity)].power;
        val = (sint16)ball_control.damage.power;
        strike_power = other + 18;
        if (val)
        {
            val = ball_control.gameplay.contact_count;
            ball_control.gameplay.repeat_contact = (uint8)1;
            ball_control.gameplay.contact_count = (uint8)(val + 1);
        }
        ball_accumulate_damage(hit_actor, number_text);
        goto powered_response;
    }
    if (val == 0x10F || val == 0x51F)
    {
        other = (sint16)ball_control.parameters.gravity_step;
        ball_control.motion.velocity[1] = ((0 - other) * 50);
        ball_control.motion.vertical_acceleration = (other);
        val = actor_motion.playback[(uint32)(hit_actor - actor_identity)].power;
        other = (sint16)ball_control.parameters.power_scale;
        product = (uint32)(((sint16)val) >> 2) * other;
        x = ball_control.motion.pos[0];
        val = (sint32)x < 0 ? product - x : product + x;
        ball_control.motion.horizontal_speed = (val);
        ball_control.damage.power = (uint16)0;
        ball_control.gameplay.state = (uint16)2;
        goto motion;
    }
    if (val != 0x412)
        goto motion;
    if ((sint16)ball_control.gameplay.state == 3)
    {
        other = (sint16)ball_control.parameters.gravity_step;
        ball_control.gameplay.state = (uint16)4;
        ball_control.participants.rebound_target = (uint8)((uint32)(other_actor - actor_identity));
        third = (sint16)ball_control.parameters.power_scale;
        ball_control.motion.velocity[1] = ((0 - other) * 72);
        ball_control.motion.vertical_acceleration = (other);
        ball_control.motion.horizontal_speed = (third * 10);
        sound_play_effect(0, 0x4DAF, 0);
        if ((sint16)ball_control.damage.power)
        {
            val = ball_control.gameplay.contact_count;
            ball_control.gameplay.repeat_contact = (uint8)1;
            ball_control.gameplay.contact_count = (uint8)(val + 1);
        }
        ball_accumulate_damage(hit_actor, number_text);
        goto motion;
    }
    other = (sint16)ball_control.parameters.gravity_step;
    val = ball_control.motion.horizontal_speed;
    ball_control.motion.vertical_acceleration = (other);
    ball_control.motion.velocity[1] = ((0 - other) * 37);
    other = (sint16)actor_motion.playback[(uint32)(hit_actor - actor_identity)].power;
    speed = ((sint32)val >> 2);
    third = (sint16)ball_control.parameters.power_scale;
    product = (other + 10) * third;
    x = ball_control.motion.pos[0];
    val = (sint32)x < 0 ? product - x : product + x;
    val -= speed;
    ball_control.motion.horizontal_speed = (val);
    if ((sint32)val < 0)
        ball_control.motion.horizontal_speed = (0);
    ball_control.damage.power = (uint16)0;
    ball_control.gameplay.state = (uint16)2;
    goto motion;

powered_response:
    val = (sint32)(sint16)strike_power;
    if ((sint32)val < 20)
        val = 20;
    else if ((sint32)val > (special_hit ? 40 : 46))
        val = special_hit ? 40 : 46;
    other = ball_control.gameplay.contact_count;
    val += other;
    other = (sint16)ball_control.parameters.deflection_scale;
    product = val * other;
    val = ball_control.gameplay.repeat_contact;
    if (val)
    {
        val = ball_control.motion.horizontal_speed;
        product += (uint32)((sint32)val >> 4);
    }
    if (special_hit)
    {
        ball_control.motion.horizontal_speed = (product);
        val = (uint32)(other_actor - actor_identity);
        other = ball_control.parameters.gravity_step;
        target_pos = vertices[val];
        val = target_pos[2];
        ball_control.gameplay.state = (uint16)2;
        ball_control.motion.vertical_acceleration = ((uint32)((sint32)(sint16)other >> 1));
        other = ball_control.motion.pos[1];
        third = actor_contact_state.first_actor_distance;
        ball_control.motion.velocity[1] = (val - other - third);
    }
    else
    {
        val = ball_control.parameters.gravity_step;
        ball_control.motion.horizontal_speed = (product);
        ball_control.motion.vertical_acceleration = ((uint32)((sint32)(sint16)val >> 2));
        val = (uint32)(other_actor - actor_identity);
        height = ball_control.motion.pos[1];
        target_pos = vertices[val];
        val = target_pos[2];
        ball_control.gameplay.state = (uint16)2;
        other = actor_contact_state.first_actor_distance;
        ball_control.motion.velocity[1] = (val - (height << 1) - other);
    }
    goto motion;

reset_wait:
    ball_control.gameplay.state = (uint16)6;
    ball_control.gameplay.phase_val = (uint8)16;
    goto motion;

missed_contact:
    val = combat_first_actor->flagged;
    col = 0;
    if (!val && !combat_second_actor->flagged)
        col = actor_contact_test_recs(first_actor, second_actor, actor_contact_state.ball_trail);
    if ((sint32)round_state.phase >= 6)
    {
        if (!combat_second_actor->active)
            col &= 2;
        else if (!combat_first_actor->active)
            col &= 1;
    }
    if (!col)
        goto motion;
    other_actor = (col & 2) ? second_actor : first_actor;
    hit_actor = (col & 2) ? first_actor : second_actor;
    hit_health = &actor_health[(uint32)(hit_actor - actor_identity)];
    val = ball_control.participants.last_hitter;
    if ((uint32)(hit_actor - actor_identity) == val && (sint16)ball_control.damage.power)
        goto motion;
    val = (uint32)(other_actor - actor_identity);
    target_pos = vertices[val];
    state = (sint16)ball_control.gameplay.state;
    target_x = target_pos[0];
    target_z = target_pos[2];
    if (work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL)
        ball_shared_resource_fields()->reset_third = 0;
    ball_control.motion.homing = (uint16)0;
    if (state != 3)
        ball_control.gameplay.state = (uint16)2;
    x = ball_control.motion.pos[0];
    z = ball_control.motion.pos[2];
    result = geometry_dir_angle12(target_x - x, target_z - z);
    speed = actor_contact_state.first_actor_distance;
    other = (sint16)ball_control.parameters.gravity_step;
    frames = (speed >> 7) + 12;
    product = (0 - other) * frames;
    ball_control.motion.heading = (uint16)result;
    height = ball_control.motion.pos[1] + 0x1000;
    val = (uint32)((sint32)product >> 1) - height;
    ball_control.motion.vertical_acceleration = (other);
    ball_control.motion.velocity[1] = (val);
    val = speed > 0x800 ? speed - 0x800 : 0x400;
    result = camera_divide(val << 8, frames);
    other = (sint16)ball_control.damage.power;
    ball_control.motion.horizontal_speed = (result);
    if (!other)
        goto repeated_contact;
    val = ball_control.participants.last_hitter;
    if (val == (uint32)(hit_actor - actor_identity))
        goto repeated_contact;
    val = ball_control.damage.power;
    ball_control.participants.last_hitter = (uint8)((uint32)(hit_actor - actor_identity));
    ball_control.participants.target = (uint8)((uint32)(other_actor - actor_identity));
    ball_control.gameplay.state = (uint16)2;
    ball_control.events.ball_damage = (uint8)1;
    actor_motion.playback[2].power = (uint16)val;
    ball_control.damage.power = (uint16)0;
    val = (uint32)(other_actor - actor_identity);
    actor_motion.control[2].attack_seen[val] = 1;
    actor_motion.control[2].attack_registered = (uint8)1;
    actor_combat[2].attack_connected = (uint8)1;
    val = (uint32)(other_actor - actor_identity);
    actor_routing[2].connected_peer = (uint8)val;
    actor_motion.control[(uint32)(hit_actor - actor_identity)].reaction_active = (uint8)1;
    actor_combat[(uint32)(hit_actor - actor_identity)].contact_pending = (uint8)1;
    ACTOR_ANIMATION_REFERENCE freeze_src = actor_motion.playback[2].animation;
    val = actor_motion_animation_identity(&freeze_src);
    const ACTOR_ANIMATION_RECORD_WIRE *freeze_wire = animation_resource_rec_view(animation_resource_payload_input(&freeze_src, val));
    val = freeze_wire ? freeze_wire->metadata_type : (uint8)animation_record_field(actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{val}}), metadata_type);
    actor_combat[(uint32)(hit_actor - actor_identity)].hit_freeze_frames = (uint16)val;
    actor_contact_state.result[(uint32)(hit_actor - actor_identity)][0].flags[ACTOR_HIT_ACTIVE] = 1;
    actor_contact_state.result[(uint32)(hit_actor - actor_identity)][0].flags[ACTOR_HIT_SOURCE] = 2;
    if ((sint16)actor_motion.playback[2].power || actor_combat[(uint32)(hit_actor - actor_identity)].airborne)
        actor_combat[(uint32)(hit_actor - actor_identity)].hit_pause_ticks = (uint16)4;
    val = actor_motion.playback[(uint32)(hit_actor - actor_identity)].guard_mask;
    other = actor_motion.playback[2].attack_mask;
    if (!(val & other))
    {
        val = (sint16)actor_motion.playback[2].power;
        if ((sint32)val >= 100 || ball_shared_resource_fields()->appearance == 9)
        {
            effects_spawn_type11((uint32)(hit_actor - actor_identity));
            attack_history_rec_event((uint32)(hit_actor - actor_identity), 0x82, 0);
            if (captured_mode == 2)
                match_control.session.variant.result.player[1].word = (6);
        }
        val = ball_control.parameters.gravity_step;
        ball_control.motion.horizontal_speed = (0);
        ball_control.gameplay.contact_count = (uint8)0;
        ball_control.damage.accumulated[0] = (uint16)0;
        ball_control.damage.accumulated[1] = (uint16)0;
        ball_control.gameplay.state = (uint16)5;
        ball_control.participants.last_hitter = (uint8)((uint32)(hit_actor - actor_identity));
        ball_control.participants.target = (uint8)((uint32)(hit_actor - actor_identity));
        ball_control.gameplay.contact_ticks = (uint8)5;
        other = (sint32)(sint16)val;
        ball_control.motion.velocity[1] = ((0 - other) * 37);
        ball_control.motion.vertical_acceleration = ((uint32)((sint32)other >> 1));
        val = (sint16)actor_motion.playback[2].power;
        sound_play_effect(0, (sint32)val < 50 ? 0x4E6D : 0x4DAF, 0);
        goto motion;
    }
    sound_play_effect(0, 0x7043, 0);
    val = (sint16)actor_motion.playback[2].power;
    if ((sint32)val >= 100 || ball_shared_resource_fields()->appearance == 9)
    {
        other = hit_health->cur;
        if ((sint32)(val << 13) >= (sint32)other)
        {
            effects_spawn_type11((uint32)(hit_actor - actor_identity));
            attack_history_rec_event((uint32)(hit_actor - actor_identity), 0x82, 0);
        }
    }
    goto motion;

repeated_contact:
    if (!ball_control.contact_sound_ticks)
    {
        sound_play_effect(0, 0x704E, 0);
        ball_control.contact_sound_ticks = (10);
    }
    ball_control.participants.last_hitter = (uint8)((uint32)(hit_actor - actor_identity));
    ball_control.participants.target = (uint8)((uint32)(other_actor - actor_identity));
    goto motion;

motion:
    angle = ball_control.motion.heading & 0xFFF;
    other = rcos(angle);
    speed = ball_control.motion.horizontal_speed;
    val = other * speed;
    angle = ball_control.motion.heading & 0xFFF;
    ball_control.motion.velocity[0] = ((uint32)((sint32)val >> 12));
    other = rsin(angle);
    speed = ball_control.motion.horizontal_speed;
    state = (sint16)ball_control.gameplay.state;
    val = other * speed;
    ball_control.motion.velocity[2] = ((uint32)((sint32)val >> 12));
    if (state == 9)
    {
        val = ball_control.gameplay.phase_val;
        other = ball_control.gameplay.phase_val;
        val = (uint16)rsin((((val << 6) & 0x1FC0)) >> 1);
        ball_control.gameplay.phase_val = (uint8)(other + 1);
        other = round_state.sim_tick;
        val = (uint32)(((sint16)val) >> 4) - 0x500;
        ball_control.motion.pos[1] = (val);
        if ((sint32)other >= 600)
        {
            ball_control.gameplay.state = (uint16)2;
            ball_control.motion.velocity[1] = (0);
        }
    }
    else
    {
        val = ball_control.motion.velocity[0];
        other = ball_control.motion.pos[0];
        third = other + (uint32)((sint32)val >> 8);
        val = ball_control.motion.velocity[1];
        ball_control.motion.pos[0] = (third);
        other = ball_control.motion.pos[1];
        third = other + (uint32)((sint32)val >> 8);
        val = ball_control.motion.velocity[2];
        ball_control.motion.pos[1] = (third);
        other = ball_control.motion.pos[2];
        ball_control.motion.pos[2] = (other + (uint32)((sint32)val >> 8));
    }
    ball_update_trail();
    val = ball_control.motion.velocity[1];
    other = ball_control.motion.vertical_acceleration;
    ball_control.motion.velocity[1] = (val + other);
    if (col && (sint16)ball_control.gameplay.state != 3)
    {
        if (!(sint16)ball_control.motion.homing)
        {
            angle = ball_control.motion.heading & 0xFFF;
            other = rcos(angle);
            speed = ball_control.motion.horizontal_speed;
            product = other * speed;
            val = ((sint32)product >> 19);
            angle = ball_control.motion.heading;
        }
        else
        {
            angle = ball_control.motion.heading & 0xFFF;
            other = rcos(angle);
            speed = ball_control.motion.horizontal_speed;
            product = other * speed;
            val = ((sint32)product >> 17);
            angle = ball_control.motion.heading;
        }
        speed = ball_control.motion.horizontal_speed;
        ball_control.rotation_step.z = (uint16)val;
        other = rsin((angle & 0xFFF));
        val = ball_control.rotation_step.z;
        product = other * speed;
        ball_control.rotation_step.x = (uint16)((uint32)(((sint16)val) >> 2));
        ball_control.rotation_step.y = (uint16)((uint32)((sint32)product >> 19));
    }
    val = ball_control.rotation.x;
    other = ball_control.rotation_step.x;
    third = ball_control.rotation_step.y;
    fourth = ball_control.rotation_step.z;
    ball_control.rotation.x = (uint16)(val + other);
    val = ball_control.rotation.y;
    other = ball_control.rotation.z;
    ball_control.rotation.y = (uint16)(val + third);
    ball_control.rotation.z = (uint16)(other + fourth);
    left = vertices[0];
    right = vertices[1];
    val = left[2];
    other = right[2];
    z = ball_control.motion.pos[2];
    other = ((sint32)(val + other) >> 1);
    if ((sint32)(z - other) >= 129)
        ball_control.motion.pos[2] = (other + 128);
    val = ball_control.motion.pos[2];
    if ((sint32)(val - other) < -128)
        ball_control.motion.pos[2] = (other - 128);
    val = (uint16)ball_control.motion.pos[2];
    third = ball_control.rotation.x;
    val -= z;
    target_slot = ball_control.participants.target;
    ball_control.rotation.x = (uint16)(third + val);
    val = target_slot;
    target_pos = vertices[val];
    val = (sint16)ball_control.motion.heading;
    target_x = target_pos[0];
    target_z = target_pos[2];
    other = ball_control.motion.heading;
    if ((sint32)val < -0x800)
        ball_control.motion.heading = (uint16)(other + 0x1000);
    val = (sint16)ball_control.motion.heading;
    other = ball_control.motion.heading;
    if ((sint32)val > 0x800)
        ball_control.motion.heading = (uint16)(other - 0x1000);
    result = (sint16)ball_control.motion.homing;
    if (!result)
        return result;
    x = ball_control.motion.pos[0];
    z = ball_control.motion.pos[2];
    result = geometry_dir_angle12(target_x - x, target_z - z);
    other = (sint16)ball_control.motion.homing;
    ball_control.motion.heading = (uint16)result;
    if (!other)
        return result;
    speed = ball_control.motion.horizontal_speed;
    if ((sint32)speed <= 0x1000)
        return 1;
    val = ball_control.motion.pos[0] - target_x;
    product = val * val;
    val = ball_control.motion.pos[2] - target_z;
    frames = geometry_integer_sqrt(product + val * val);
    speed = ball_control.motion.horizontal_speed;
    frames = camera_divide(frames, ((sint32)speed >> 8));
    val = ball_control.motion.vertical_acceleration;
    product = frames * val;
    target_slot = ball_control.participants.target;
    vertical = ball_control.motion.velocity[1];
    height = actor_pose_hierarchy[target_slot].node[1].world.word[6];
    val = ball_control.motion.pos[1];
    val += (uint32)((sint32)(vertical + product) >> 8);
    val -= height;
    val <<= 8;
    result = camera_divide(vertical - val, frames);
    result = (vertical * 13 + result * 3) << 8;
    result = ((sint32)result >> 12);
    ball_control.motion.velocity[1] = (result);
    return result;
}

static uint32 ball_update_appearance(void)
{
    uint32 decay;
    uint32 val;
    uint32 other;
    uint32 sel;
    sint32 state;
    sint32 amount;
    sint32 velocity;
    VECTOR motion_vector = {0};
    FUNCTION_MARKER(0x800B2A4C, "SLUS_004.02-BNS-logical-03");
    decay = (sint16)ball_control.motion.homing == 0;
    if (!decay)
    {
        if ((sint16)ball_control.deform.amount < 128)
        {
            ball_control.gameplay.deform_decay = (uint8)0;
            motion_vector.vx = ball_control.motion.velocity[0];
            motion_vector.vy = ball_control.motion.velocity[1];
            motion_vector.vz = ball_control.motion.velocity[2];
            ball_align_deform(&ball_control.deform.rotation, &motion_vector);
            amount = (sint16)ball_control.deform.amount * 2;
            velocity = ball_control.motion.horizontal_speed;
            val = ball_control.deform.rotation.z;
            ball_control.deform.rotation.z = (uint16)(val + 1024);
            val = (uint32)(amount / 3) + (uint32)((velocity >> 6) / 3);
            ball_control.deform.amount = (uint16)val;
        }
        else
        {
            decay = ball_control.gameplay.deform_decay != 0;
        }
    }
    if (decay)
    {
        amount = (sint16)ball_control.deform.amount;
        val = ball_control.deform.amount;
        val -= (uint32)((amount + 16) >> 4);
        ball_control.deform.amount = (uint16)val;
    }
    state = (sint16)ball_control.gameplay.state;
    if (state == 6)
    {
        ball_shared_resource_fields()->appearance = (uint8)1;
        return 1;
    }
    if (state == 1 || state == 8)
    {
        ball_shared_resource_fields()->appearance = (uint8)0;
        return state;
    }
    if (state == 7)
    {
        ball_shared_resource_fields()->appearance = (uint8)2;
        return 2;
    }
    if ((sint16)ball_control.damage.power == 0)
    {
        if (ball_control.gameplay.contact_ticks)
        {
            ball_shared_resource_fields()->appearance = (uint8)5;
            return 5;
        }
        state = (sint16)ball_control.gameplay.state;
        ball_shared_resource_fields()->appearance = (uint8)(state == 3 ? 4 : 3);
        return 3;
    }
    val = ball_control.participants.last_hitter;
    sel = val;
    amount = (sint16)ball_control.damage.power;
    ball_control.gameplay.phase_val = (uint8)sel;
    if (amount < 100)
    {
        if (ball_control.gameplay.contact_ticks == 5)
            effects_spawn_ball_variant(ball_control.gameplay.phase_val, 0);
        val = ball_control.gameplay.phase_val;
        ball_shared_resource_fields()->appearance = (uint8)(val ? 7 : 6);
    }
    else
    {
        if (ball_control.gameplay.contact_ticks == 5)
            effects_spawn_ball_variant(ball_control.gameplay.phase_val, 1);
        ball_shared_resource_fields()->appearance = (uint8)9;
    }
    val = ball_control.gameplay.contact_ticks;
    if (!val)
        return 0;
    other = ball_control.gameplay.repeat_contact;
    val = other ? 8 : 5;
    ball_shared_resource_fields()->appearance = (uint8)val;
    return val;
}

void ball_update_gameplay(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 incoming_col)
{
    const uint32 *vertices[2];
    uint32 val;
    uint32 owner;
    uint32 first;
    uint32 second;
    uint32 highlighted;
    uint32 preserve;
    FUNCTION_MARKER(0x800B094C, "SLUS_004.02-BNS-logical-03");
    vertices[0] = &actor_pose_root[(uint32)(actor - actor_identity)].word[5];
    vertices[1] = &actor_pose_root[(uint32)(opponent - actor_identity)].word[5];
    val = round_state.phase;
    owner = work_memory.mode_state.address;
    if (val == 1)
        match_control.session.variant.result.player[1].word = (2);
    val = ball_control.contact_sound_ticks;
    if ((sint32)val > 0)
        ball_control.contact_sound_ticks = (val - 1);
    if (!round_state.simulation_hold && !round_state.pause.sim_owner)
    {
        replay_update_ball();
        if (!round_state.replay_state)
        {
            ball_step_simulation(actor, opponent, vertices, incoming_col);
            ball_update_appearance();
        }
        else if ((((uint32)ball_shared_resource_fields()->appearance << 16) | ((uint32)ball_control.gameplay.phase_val << 24)) == 0x05020000)
        {
            sound_play_effect(0, 0x4E6E, 0);
        }
    }
    first = vertices[0][2];
    second = vertices[1][2];
    ball_draw_court(first, second, owner);
    if ((sint16)ball_control.gameplay.state)
        ball_draw_model(owner);
    if (round_state.pause.menu_action == 2 && match_control.session.human_count != 1)
        return;
    highlighted = 0;
    if ((sint16)ball_control.damage.power)
    {
        val = ball_control.participants.last_hitter;
        highlighted = (uint32)1 << (val & 31);
    }
    first = (sint16)ball_control.damage.accumulated[0];
    second = (sint16)ball_control.damage.accumulated[1];
    hud_draw_ball_power(first, 100, second, highlighted);
    preserve = 0;
    if (round_state.pause.sim_owner || round_state.simulation_hold)
        preserve = 1;
    ball_messages_draw(preserve);
    return;
}

const uint32 *ball_get_pos(void)
{
    FUNCTION_MARKER(0x800B4484, "SLUS_004.02-BNS-logical-03");
    return ball_control.motion.pos;
}

void ball_reset_controls(void)
{
    FUNCTION_MARKER(0x800B4794, "SLUS_004.02-BNS-logical-03");
    ball_reset_player_control(0);
    ball_reset_player_control(1);
}

uint32 ball_draw_selection(void)
{
    uint32 owner;
    uint32 first;
    uint32 second;
    uint32 distance;
    uint8 *suffix;
    uint8 *text_buffer;
    const uint8 *text;
    uint32 len;
    uint32 x;
    uint32 damage;

    FUNCTION_MARKER(0x800B5478, "SLUS_004.02-BNS-logical-03");
    owner = ball_legacy_arena_base();
    ball_control.rotation.y = (uint16)(ball_control.rotation.y + 8);
    ball_draw_model(owner);
    if (match_control.session.variant.result.totals.byte[3] != 3)
        return 3;
    first = ball_control.motion.pos[0];
    second = ball_control.motion.velocity[0];
    distance = first - second;
    if ((sint32)distance < 0)
        distance = second - first;
    if ((sint32)distance >= 64)
        return 0;
    text_buffer = render_workspace.text_buffer;
    suffix = text_copy_to_buffer(text_buffer, text_format_prefix);
    text = ball_selection_titles[match_control.session.variant.result.totals.byte[1]][0];
    text_copy_to_buffer(suffix, text);
    text = ball_selection_titles[match_control.session.variant.result.totals.byte[1]][0];
    len = (uint32)strlen((const char *)text);
    x = 184 - ((len * 9) >> 1);
    text_render_native(text_buffer, (uint32)11, (uint32)0, x, (uint32)324);
    suffix = text_copy_to_buffer(text_buffer, text_format_prefix);
    text = ball_selection_titles[match_control.session.variant.result.totals.byte[1]][1];
    text_copy_to_buffer(suffix, text);
    text = ball_selection_titles[match_control.session.variant.result.totals.byte[1]][1];
    len = (uint32)strlen((const char *)text);
    x = 184 - ((len * 13) >> 1);
    text_render_native(text_buffer, (uint32)4, (uint32)1, x, (uint32)342);
    suffix = text_copy_to_buffer(text_buffer, text_format_prefix);
    text_copy_to_buffer(suffix, ball_mode_text_800b0644);
    text_render_native(text_buffer, (uint32)5, (uint32)0, (uint32)135, (uint32)414);
    suffix = text_copy_to_buffer(text_buffer, text_format_prefix);
    text_copy_to_buffer(suffix, ball_mode_text_800b0650);
    damage = match_control.session.variant.result.totals.byte[1] * 20 + 60;
    return text_render_native(text_buffer, (uint32)6, (uint32)1, (uint32)160, (uint32)432, damage, (uint32)0, (uint32)201, (uint32)438);
}

uint32 ball_reset_round(void)
{
    uint32 object = work_memory.mode_state.address;
    uint32 mode = round_state.number;
    uint32 player;
    uint32 opponent;
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 half_width;
    uint32 colors[9];
    uint32 grp;
    uint32 i;
    BALL_RENDER_PACKETS *packets;
    sint32 shade;
    sint32 idx;
    FUNCTION_MARKER(0x800B0B14, "SLUS_004.02-BNS-logical-03");
    ball_control.gameplay.state = (uint16)0;
    if (work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL)
        ball_shared_resource_fields()->model_flags = 0;
    ball_control.gameplay.phase_val = (uint8)(mode == 1 ? 100 : 40);
    if (work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL)
        ball_shared_resource_fields()->model_parent_word = 0;
    ball_copy_default_matrix(&ball_control.model_matrix);
    ball_control.motion.pos[0] = (match_control.session.variant.result.totals.byte[0] ? 0xD00 : 0xFFFFF300);
    player = match_control.session.variant.result.totals.byte[0];
    ball_control.participants.last_hitter = (uint8)player;
    opponent = 1u - match_control.session.variant.result.totals.byte[0];
    y = (sint16)ball_control.parameters.gravity_step;
    ball_control.motion.pos[1] = (0xFFFFFB00);
    ball_control.rotation_step.x = (uint16)32;
    ball_control.rotation_step.y = (uint16)16;
    ball_control.motion.pos[2] = (0);
    ball_control.motion.horizontal_speed = (0);
    if (work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL)
        ball_shared_resource_fields()->reset_third = 0;
    ball_control.damage.accumulated[0] = (uint16)0;
    ball_control.damage.accumulated[1] = (uint16)0;
    ball_control.damage.power = (uint16)0;
    ball_control.motion.velocity[1] = (0);
    ball_control.motion.velocity[2] = (0);
    ball_control.motion.velocity[0] = (0);
    if (work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL)
        ball_shared_resource_fields()->reset_second = 0;
    ball_control.motion.vertical_acceleration = (0);
    if (work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL)
        ball_shared_resource_fields()->reset_first = 0;
    ball_control.rotation.z = (uint16)0;
    ball_control.rotation.y = (uint16)0;
    ball_control.rotation.x = (uint16)0;
    ball_control.rotation_step.z = (uint16)4;
    ball_control.motion.heading = (uint16)0;
    ball_control.motion.homing = (uint16)0;
    ball_control.deform.rotation.z = (uint16)0;
    ball_control.deform.rotation.y = (uint16)0;
    ball_control.deform.rotation.x = (uint16)0;
    ball_control.deform.amount = (uint16)0;
    ball_control.gameplay.contact_ticks = (uint8)0;
    ball_control.participants.target = (uint8)opponent;
    ball_control.motion.vertical_acceleration = (y);
    ball_control.gameplay.contact_count = (uint8)0;
    actor_contact_state.ball_sphere.radius = 0x260;
    x = ball_control.motion.pos[0];
    y = ball_control.motion.pos[1];
    z = ball_control.motion.pos[2];
    actor_contact_state.ball_sphere.radius_sq = 0x5A400;
    actor_contact_state.ball_sphere.pos.x = x;
    actor_contact_state.ball_sphere.pos.y = y;
    actor_contact_state.ball_sphere.pos.z = z;
    ball_update_initial_trail();
    ball_update_initial_trail();
    half_width = ball_control.parameters.court_half_width;
    for (i = 0; i < 9; ++i)
    {
        z = (-8000 + (sint32)i * 1536);
        ball_control.court_vertices[0][i * 2].vector.vx = (sint16)0xFF9C;
        ball_control.court_vertices[0][i * 2 + 1].vector.vx = (sint16)100;
        ball_control.court_vertices[0][i * 2].vector.vy = (sint16)0;
        ball_control.court_vertices[0][i * 2 + 1].vector.vy = (sint16)0;
        ball_control.court_vertices[0][i * 2].vector.vz = (sint16)z;
        ball_control.court_vertices[0][i * 2 + 1].vector.vz = (sint16)z;
        ball_control.court_vertices[1][i * 2].vector.vx = (sint16)(0u - half_width);
        ball_control.court_vertices[1][i * 2 + 1].vector.vx = (sint16)half_width;
        ball_control.court_vertices[1][i * 2].vector.vy = (sint16)0;
        ball_control.court_vertices[1][i * 2 + 1].vector.vy = (sint16)0;
        ball_control.court_vertices[1][i * 2].vector.vz = (sint16)z;
        ball_control.court_vertices[1][i * 2 + 1].vector.vz = (sint16)z;
    }
    for (idx = 8; idx >= 0; --idx)
    {
        shade = idx >= 4 ? 48 * (8 - idx) : 192 - 48 * (4 - idx);
        x = shade > 0 ? (uint32)shade & 255 : 0;
        colors[idx] = 0x3A000000 | (x << 16) | (x << 8) | x;
    }
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        const uint8 *resource_bytes = storage.data;
        uint32 wire_address = object + BALL_PACKET_OFFSET;

        if (!object)
        {
            packets = &work_unallocated_carry.ball_render.packets;
        }
        else
        {
            uint32 offset = wire_address - storage.address;

            XASSERT(resource_bytes != NULL && offset <= storage.size && sizeof(*packets) <= storage.size - offset);
            packets = (BALL_RENDER_PACKETS *)(resource_bytes + offset);
        }
    }
    for (grp = 0; grp < 2; ++grp)
    {
        for (idx = 7; idx >= 0; --idx)
        {
            POLY_G4 *poly = &packets->court_quads[grp][idx];
            LINE_G2 *line = packets->court_lines[grp][idx];
            poly->p[2].rgbc.rgbc = colors[idx + 1];
            poly->p[3].rgbc.rgbc = colors[idx + 1];
            poly->p[0].rgbc.rgbc = colors[idx];
            poly->p[1].rgbc.rgbc = colors[idx];
            setlen(poly, 8);
            setcode(poly, 0x3A);
            line[1].p[1].rgbc.rgbc = colors[idx + 1];
            line[1].p[0].rgbc.rgbc = colors[idx];
            setlen(&line[1], 4);
            setcode(&line[1], 0x52);
            line[0].p[0].rgbc.rgbc = colors[idx];
            line[0].p[1].rgbc.rgbc = colors[idx + 1];
            setlen(&line[0], 4);
            setcode(&line[0], 0x52);
        }
        SetDrawMode(&packets->court_mode[grp], 0, 1, 32, NULL);
    }
    for (grp = 0; grp < 2; ++grp)
    {
        for (i = 0; i < 16; ++i)
        {
            POLY_G3 *poly = &packets->model_triangles[grp][i];
            setRGB0(poly, 0x80, 0x80, 0x80);
            setPolyG3(poly);
            setSemiTrans(poly, 0);
        }
        for (i = 0; i < 32; ++i)
        {
            POLY_G4 *poly = &packets->model_quads[grp][i];
            setRGB0(poly, 0x80, 0x80, 0x80);
            setPolyG4(poly);
            setSemiTrans(poly, 0);
        }
        for (i = 0; i < 4; ++i)
        {
            POLY_F4 *shadow = &packets->shadow[grp][i];
            POLY_G3 *flash = &packets->flash[grp][i];
            setPolyF4(shadow);
            setSemiTrans(shadow, 0);
            setRGB0(flash, 0xFF, 0xFF, 0xFF);
            setRGB1(flash, 0x30, 0x30, 0x30);
            setRGB2(flash, 0x30, 0x30, 0x30);
            setPolyG3(flash);
            setSemiTrans(flash, 1);
        }
        SetDrawMode(&packets->flash_mode[grp], 0, 1, 32, NULL);
    }
    for (grp = 0; grp < 2; ++grp)
    {
        for (i = 0; i < 4; ++i)
        {
            x = actor_render_stage_auxiliary_color(stage_selection.stage);
            packets->shadow[grp][i].rgbc.rgbc = x | 0x29000000;
        }
    }
    return 0;
}

#include <string.h>

#include "actor.h"
#include "game_functions.h"

static uint32 actor_reset_contact_pos(const ACTOR_IDENTITY *object);
static uint32 actor_compute_event_damage(const ACTOR_IDENTITY *actor);
static uint32 actor_adjust_contact_distance(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second, uint32 value);

typedef struct ACTOR_ROOT_REMAINDER
{
    uint32 x;
    uint32 z;
} ACTOR_ROOT_REMAINDER;

static ACTOR_ROOT_REMAINDER actor_root_remainders[3];

typedef struct ACTOR_CORRECTION_STATE
{
    uint32 maximum[3];
    uint32 step[3];
    uint32 link_active;
    uint32 prev_flagged_count;
} ACTOR_CORRECTION_STATE;

static ACTOR_CORRECTION_STATE actor_correction;

void actor_reset_correction_state(void)
{
    uint32 idx;
    actor_correction = (ACTOR_CORRECTION_STATE){
        {0,    0,    0   },
        {2000, 2000, 2000},
        0, 0
    };
    for (idx = 0; idx < 3; ++idx)
    {
        actor_root_remainders[idx].x = 0;
        actor_root_remainders[idx].z = 0;
    }
}

ACTOR_ROUTING actor_routing[3];
ACTOR_IDENTITY actor_identity[3];
ACTOR_TRANSFORM actor_transform[3];
ACTOR_HEALTH_STATE actor_health[3];
ACTOR_COMBAT_STATE actor_combat[3];

static const uint32 actor_team_recovery_weights[8] = {64, 51, 41, 32, 23, 16, 16, 16};

static const uint32 actor_survival_recovery_weights[8] = {112, 72, 64, 55, 45, 36, 27, 27};

static const uint32 actor_health_limits[9] = {6225920, 7208960, 8192000, 9175040, 10158080, 11141120, 12124160, 13107200, 8519680};

static const uint8 actor_random_motion_characters[22] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 9, 16, 19, 17, 18, 14, 20};

static const sint8 actor_model_map[92] = {0, 1, -1, -1, 2, 3, 40, -1, 4, 5, -1, -1, 6, 7, -1, -1, 8, 9, -1, -1, 10, 11, 36, -1, 12, 13, -1, -1, 14, 15, 38, -1, 16, 17, 37, -1, 18, 19, 39, -1, 20, 21, -1, -1, 22, 23, -1, -1, 24, 25, -1, -1, 26, 27, -1, -1, 28, 29, -1, -1, 30, 31, -1, -1, 34, 35, 51, -1, 42, 43, -1, -1, 36, 41, 46, -1, 44, 45, -1, -1, 32, 33, -1, -1, 47, 48, 49, 50, 0, 0, 0, 0};

static const uint8 actor_name_paul[5] = {'P', 'A', 'U', 'L', 0};
static const uint8 actor_name_law[4] = {'L', 'A', 'W', 0};
static const uint8 actor_name_lei[4] = {'L', 'E', 'I', 0};
static const uint8 actor_name_king[5] = {'K', 'I', 'N', 'G', 0};
static const uint8 actor_name_yoshimitsu[11] = {'Y', 'O', 'S', 'H', 'I', 'M', 'I', 'T', 'S', 'U', 0};
static const uint8 actor_name_nina[5] = {'N', 'I', 'N', 'A', 0};
static const uint8 actor_name_hwoarang[9] = {'H', 'W', 'O', 'A', 'R', 'A', 'N', 'G', 0};
static const uint8 actor_name_xiaoyu[7] = {'X', 'I', 'A', 'O', 'Y', 'U', 0};
static const uint8 actor_name_eddy[5] = {'E', 'D', 'D', 'Y', 0};
static const uint8 actor_name_tiger[6] = {'T', 'I', 'G', 'E', 'R', 0};
static const uint8 actor_name_jin[4] = {'J', 'I', 'N', 0};
static const uint8 actor_name_julia[6] = {'J', 'U', 'L', 'I', 'A', 0};
static const uint8 actor_name_kuma[5] = {'K', 'U', 'M', 'A', 0};
static const uint8 actor_name_panda[6] = {'P', 'A', 'N', 'D', 'A', 0};
static const uint8 actor_name_bryan[6] = {'B', 'R', 'Y', 'A', 'N', 0};
static const uint8 actor_name_heihachi[9] = {'H', 'E', 'I', 'H', 'A', 'C', 'H', 'I', 0};
static const uint8 actor_name_ogre[5] = {'O', 'G', 'R', 'E', 0};
static const uint8 actor_name_mokujin[8] = {'M', 'O', 'K', 'U', 'J', 'I', 'N', 0};
static const uint8 actor_name_gun_jack[9] = {'G', 'U', 'N', ' ', 'J', 'A', 'C', 'K', 0};
static const uint8 actor_name_gon[4] = {'G', 'O', 'N', 0};
static const uint8 actor_name_anna[5] = {'A', 'N', 'N', 'A', 0};
static const uint8 actor_name_doctor_b[10] = {'D', 'O', 'C', 'T', 'O', 'R', ' ', 'B', '.', 0};
static const uint8 actor_name_true_ogre[10] = {'T', 'R', 'U', 'E', ' ', 'O', 'G', 'R', 'E', 0};
static const uint8 actor_name_crow[5] = {'C', 'R', 'O', 'W', 0};
static const uint8 actor_name_falcon[7] = {'F', 'A', 'L', 'C', 'O', 'N', 0};
static const uint8 actor_name_hawk[5] = {'H', 'A', 'W', 'K', 0};
static const uint8 actor_name_owl[4] = {'O', 'W', 'L', 0};
static const uint8 actor_name_empty[3] = {0, 0, 0};

static const ACTOR_CHARACTER_RECORD actor_character_recs[30] = {
    {{actor_name_paul, 0x800221AC},       0,  32, 0,  0,  0,  7 },
    {{actor_name_law, 0x800221C0},        1,  26, 1,  1,  1,  8 },
    {{actor_name_lei, 0x800221D0},        2,  19, 2,  2,  5,  9 },
    {{actor_name_king, 0x800221E0},       3,  30, 3,  3,  11, 10},
    {{actor_name_yoshimitsu, 0x800221F4}, 4,  74, 4,  4,  2,  11},
    {{actor_name_nina, 0x8002220C},       5,  30, 5,  5,  9,  12},
    {{actor_name_hwoarang, 0x80022220},   6,  71, 6,  6,  4,  13},
    {{actor_name_xiaoyu, 0x80022238},     7,  46, 7,  7,  3,  14},
    {{actor_name_xiaoyu, 0x80022238},     7,  46, 7,  7,  7,  14},
    {{actor_name_eddy, 0x80022258},       8,  33, 8,  8,  10, 15},
    {{actor_name_tiger, 0x8002226C},      21, 37, 8,  8,  10, 28},
    {{actor_name_jin, 0x80022280},        9,  20, 9,  9,  8,  16},
    {{actor_name_jin, 0x80022280},        9,  20, 9,  9,  7,  16},
    {{actor_name_julia, 0x8002229C},      10, 37, 10, 10, 12, 17},
    {{actor_name_kuma, 0x800222B0},       11, 36, 11, 11, 1,  18},
    {{actor_name_panda, 0x800222C4},      20, 42, 12, 11, 1,  18},
    {{actor_name_bryan, 0x800222D8},      12, 41, 13, 12, 0,  19},
    {{actor_name_heihachi, 0x800222EC},   13, 57, 14, 13, 12, 20},
    {{actor_name_ogre, 0x80022304},       14, 35, 15, 14, 6,  21},
    {{actor_name_mokujin, 0x80022318},    15, 55, 16, 9,  2,  22},
    {{actor_name_gun_jack, 0x8002232C},   16, 63, 17, 16, 9,  23},
    {{actor_name_gon, 0x80022344},        17, 28, 18, 19, 13, 26},
    {{actor_name_anna, 0x80022354},       18, 36, 19, 17, 9,  24},
    {{actor_name_doctor_b, 0x80022368},   19, 67, 20, 18, 14, 25},
    {{actor_name_true_ogre, 0x80022380},  14, 35, 21, 14, 6,  27},
    {{actor_name_crow, 0x80022398},       22, 37, 22, 20, 15, 1 },
    {{actor_name_falcon, 0x800223AC},     23, 49, 22, 20, 16, 1 },
    {{actor_name_hawk, 0x800223C0},       24, 34, 22, 20, 17, 1 },
    {{actor_name_owl, 0x800223D4},        25, 27, 22, 20, 18, 1 },
    {{actor_name_empty, 0x800223E4},      0,  0,  0,  20, 10, 1 },
};

static const uint8 actor_character_rec_keys[92] = {
    0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 22, 22, 6, 6, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 13, 13, 14, 15, 14, 15, 16, 16, 16, 16, 17, 17, 17, 17, 18, 18, 24, 24, 19, 19, 19, 19, 20, 20, 20, 20, 21, 21, 21, 21, 22, 22, 22, 22, 23, 23, 23, 23, 24, 24, 24, 24, 25, 26, 27, 28, 29, 29, 29, 29,
};

const ACTOR_CHARACTER_RECORD *actor_lookup_character_rec(sint32 key)
{
    if (key < 0)
        return NULL;
    if (key >= 92)
        key = 88;
    return &actor_character_recs[actor_character_rec_keys[key]];
}

const ACTOR_CHARACTER_RECORD *actor_get_character_rec_by_key(sint32 key)
{
    FUNCTION_MARKER(0x8004EFC8, "SLUS_004.02");
    return actor_lookup_character_rec(key);
}

uint32 actor_model_for_variant(uint16 variant_key)
{
    FUNCTION_MARKER(0x800361A8, "SLUS_004.02");
    return variant_key < 92 ? (uint32)actor_model_map[variant_key] : 0xFFFFFFFF;
}

uint32 actor_set_model(ACTOR_IDENTITY *actor, uint32 model_slot)
{
    ACTOR_IDENTITY *head;
    uint32 idx;
    uint32 result;
    FUNCTION_MARKER(0x800361EC, "SLUS_004.02");
    head = actor;
    head->variant_key = (uint16)(0);
    for (idx = 0; idx < 92; ++idx)
    {
        if ((uint32)actor_model_map[idx] == model_slot)
        {
            head->variant_key = (uint16)((uint16)idx);
            break;
        }
    }
    idx = head->variant_key;
    result = idx < 92 ? (uint32)actor_model_map[(uint32)(sint32)(sint16)idx] : 0xFFFFFFFF;
    head->model = (uint16)((uint16)result);
    return result;
}

uint32 actor_set_character(ACTOR_IDENTITY *actor, uint32 character, uint32 variant)
{
    ACTOR_IDENTITY *head;
    uint32 packed = character * 4 + (variant & 3);
    const ACTOR_CHARACTER_RECORD *rec;
    FUNCTION_MARKER(0x8004F274, "SLUS_004.02");
    head = actor;
    rec = actor_lookup_character_rec(packed);
    head->character = ((uint16)character);
    head->variant_key = ((uint16)packed);
    head->motion_character = ((rec->motion_character));
    head->sound_character = (rec->sound_character);
    uint32 model = actor_model_for_variant(head->variant_key);
    head->model = (uint16)model;
    return model;
}

ACTOR_ANIMATION_REFERENCE actor_get_animation(const ACTOR_IDENTITY *actor, sint16 key)
{
    const ACTOR_IDENTITY *head;
    ACTOR_MOTION_RESOURCE_SOURCE resource;
    const ACTOR_MOTION_RESOURCE_HEADER *owner;
    uint32 table;
    const uint32 *intro_recs;
    FUNCTION_MARKER(0x8002D178, "SLUS_004.02");
    head = actor;
    resource = actor_motion.banks[(uint32)head->side];
    owner = resource.header;
    table = owner->wire->sections[MOTION_RESOURCE_ANIMATIONS];
    if (game_flow.scr == 6 && match_control.session.mode == 6 && owner == work_memory.animation_banks.header && owner->wire->relocated && owner->wire->rec_count == 22 && owner->wire->sections[MOTION_RESOURCE_RECORDS] == 0x800DD960 && table == 0x800DDE30 && (key == 0 || (key >= 3438 && key <= 3459)))
    {
        intro_recs = intro_showcase_animation_recs();
        return (ACTOR_ANIMATION_REFERENCE){{intro_recs[key == 0 ? 0 : (uint32)key - 3437]}};
    }
    XASSERT(key >= 0 && key < ACTOR_ANIMATION_DIRECTORY_COUNT);
    if (key < 0 || key >= ACTOR_ANIMATION_DIRECTORY_COUNT)
        return (ACTOR_ANIMATION_REFERENCE){{0}};
    ACTOR_RESOURCE_INPUT input = motion_resource_section_input(resource, MOTION_RESOURCE_ANIMATIONS);
    XASSERT(input.data != NULL && input.size >= ACTOR_ANIMATION_DIRECTORY_COUNT * sizeof(uint32));
    if (!input.data || input.size < ACTOR_ANIMATION_DIRECTORY_COUNT * sizeof(uint32))
        return (ACTOR_ANIMATION_REFERENCE){{0}};
    ACTOR_MOTION_SECTION_VIEW animations = motion_animation_section_view(input, ACTOR_ANIMATION_DIRECTORY_COUNT * sizeof(uint32));
    return (ACTOR_ANIMATION_REFERENCE){{motion_animation_table_entry(animations, key)}};
}

uint32 actor_reset_round(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 reset_pos)
{
    ACTOR_RENDER_ACTOR *render_actor = &actor_render_state.actor[(uint32)(actor - actor_identity)];
    ACTOR_TRANSFORM *head;
    uint32 opponent_idx;
    uint32 slot;
    uint32 x;
    uint32 z = 0;
    uint32 angle;
    FUNCTION_MARKER(0x8002BD78, "SLUS_004.02");
    ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    ACTOR_IDENTITY *identity_actor = &actor_identity[(uint32)(actor - actor_identity)];
    ACTOR_POSE_BLEND *blend_actor = &actor_pose_blend[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    ACTOR_HEALTH_STATE *health_state = &actor_health[(uint32)(actor - actor_identity)];
    head = &actor_transform[(uint32)(actor - actor_identity)];
    opponent_idx = (uint32)(opponent - actor_identity);
    slot = (uint32)(actor - actor_identity);
    identity_actor->opponent_slot = (uint8)opponent_idx;
    if (reset_pos)
    {
        x = slot ? 1000 : 0xFFFFFC18;
        angle = slot ? 0xFFFFC000 : 0x4000;
    }
    else
    {
        x = head->pos[0];
        z = head->pos[2];
        angle = head->angle[1];
    }
    actor_reset_contact_pos(actor);
    actor_motion_begin_round(actor, opponent);
    head->angle[1] = (uint16)angle;
    head->pos[0] = (sint32)x;
    head->pos[1] = (0);
    head->pos[2] = (sint32)z;
    head->angle[0] = (uint16)0;
    head->angle[2] = (uint16)0;
    transform_actor->facing[0].heading = (uint16)angle;
    transform_actor->facing[0].mag = (uint16)angle;
    render_actor->scr.x = (uint16)(slot ? 100 : 0xFFFFFF9C);
    actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[6] = 0xFFFFFA6F;
    actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[1].world.word[6] = 0xFFFFFBE5;
    actor_pose_root[(uint32)(actor - actor_identity)].word[5] = (x);
    actor_pose_root[(uint32)(actor - actor_identity)].word[7] = (z);
    actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[5] = x;
    actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[7] = z;
    actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[1].world.word[5] = x;
    actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[1].world.word[7] = z;
    ACTOR_CONTACT_VECTOR *delta = &actor_contact_state.displacement[slot];
    delta->x = (0);
    delta->y = (0);
    delta->z = (0);
    if (match_control.session.options.data.restore_health)
    {
        uint32 saved = health_state->saved;
        health_state->cur = (saved);
        if (!saved || (sint32)health_state->max < (sint32)saved)
            health_state->cur = (health_state->max);
    }
    else
    {
        health_state->cur = (health_state->max);
    }
    motion_playback_actor->landing_timer = (uint16)0xFFFF;
    health_state->ratio = (uint16)0;
    motion_playback_actor->special_pose = (uint16)0;
    motion_control_actor->approach_mode = (uint8)0;
    motion_control_actor->velocity_active = (uint16)0;
    motion_control_actor->vertical_mode = (uint16)0;
    motion_control_actor->velocity_x = (uint16)0;
    motion_control_actor->velocity_y = (uint16)0;
    motion_control_actor->velocity_z = (uint16)0;
    motion_control_actor->sequence_history_enabled = (uint8)0;
    motion_control_actor->reaction_active = (uint8)0;
    motion_control_actor->guard_retained = (uint8)0;
    motion_control_actor->alternate_pose = (uint8)0;
    motion_control_actor->attack_power_class = (uint8)0;
    motion_control_actor->button_latch_hold = (uint8)0;
    motion_control_actor->blend_trigger = (uint8)0;
    motion_control_actor->hold_pose = (uint8)0;
    motion_control_actor->counter_pose = (uint8)0;
    motion_control_actor->pos_change_kind = (uint8)0;
    combat_actor->round_result = (uint16)0;
    combat_actor->finish_pose = (uint16)0;
    combat_actor->hit_pause_ticks = (uint16)0;
    combat_actor->movement_ticks = (uint16)0;
    combat_actor->movement_script_ticks = (uint16)0;
    combat_actor->rotation_ticks = (uint16)0;
    combat_actor->rotation_step = (uint16)0;
    combat_actor->reaction_ticks = (uint16)0;
    combat_actor->recovery_ticks = (uint16)0;
    combat_actor->push_bonus = (uint16)0;
    combat_actor->push_bonus_ticks = (uint16)0;
    combat_actor->counter_window_ticks = (uint16)0;
    combat_actor->command_cooldown = (uint16)0;
    combat_actor->event_damage = (uint16)0;
    combat_actor->counter_hit = (uint8)0;
    combat_actor->range_hit = (uint8)0;
    combat_actor->guarded = (uint8)0;
    combat_actor->hit = (uint8)0;
    combat_actor->knocked_out = (uint8)0;
    combat_actor->damage_mag = (uint16)0;
    combat_actor->airborne = (uint8)0;
    combat_actor->script_damage = (uint16)0;
    motion_control_actor->root_delta_pending = (uint8)0;
    motion_control_actor->approach_target_pending = (uint8)0;
    motion_control_actor->reserved_motion_flag = (uint8)0;
    motion_control_actor->script_transition_pending = (uint8)0;
    combat_actor->col_disabled = (uint8)0;
    combat_actor->active = (uint8)1;
    combat_actor->flagged = (uint8)0;
    combat_actor->force_ai_active = (uint8)0;
    combat_actor->force_input_orientation = (uint8)0;
    blend_actor->duration = (0);
    blend_actor->progress = (0);
    blend_actor->fraction = (uint16)0;
    blend_actor->root_delta[0] = (uint16)0;
    blend_actor->root_delta[1] = (uint16)0;
    blend_actor->root_delta[2] = (uint16)0;
    actor_contact_reset_results(actor);
    actor_contact_state.sel_result[(uint32)(actor - actor_identity)] = &actor_contact_state.result[(uint32)(actor - actor_identity)][0];
    actor_reset_sound_sequence(actor);
    actor_contact_init_hit_radii(actor);
    actor_render_set_default_tex_target(actor, 10);
    return actor_contact_seed_root_motion(actor);
}

uint32 actor_health_update_ratio(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 row, divisor, health, val;
    FUNCTION_MARKER(0x8003E438, "SLUS_004.02");
    ACTOR_HEALTH_STATE *health_state;
    for (row = 0; row < 2; ++row)
    {
        health_state = &actor_health[(uint32)(actor - actor_identity)];
        divisor = health_state->max;
        health = health_state->cur;
        divisor = ((sint32)divisor >> 12);
        val = health + divisor - 1;
        val = divisor ? val / divisor : 0xFFFFFFFF;
        health_state->ratio = ((uint16)val);
        actor = opponent;
    }
    return 0;
}

uint32 actor_health_save_round(const ACTOR_IDENTITY *first_actor, const ACTOR_IDENTITY *second_actor)
{
    uint32 side, mode, owner, cur, maximum, idx, numerator, multiplier, elapsed, result;
    FUNCTION_MARKER(0x800517EC, "SLUS_004.02");
    const ACTOR_IDENTITY *actor;
    ACTOR_HEALTH_STATE *health_state;
    for (side = 0; side < 2; ++side)
    {
        actor = side ? second_actor : first_actor;
        health_state = &actor_health[(uint32)(actor - actor_identity)];
        mode = match_control.session.mode;
        if (mode == 2)
        {
            owner = match_control.session.winner;
            cur = health_state->cur;
            if (side != owner || cur == 0)
            {
                health_state->saved = (cur);
                continue;
            }
            maximum = health_state->max;
            numerator = cur << 3;
            idx = maximum ? numerator / maximum : 0xFFFFFFFF;
            if (idx >= 8)
                idx = 7;
            multiplier = actor_team_recovery_weights[idx];
        }
        else if (mode == 4)
        {
            owner = match_control.session.winner;
            cur = health_state->cur;
            if (side != owner)
            {
                health_state->saved = (cur);
                continue;
            }
            owner = match_control.session.human_side;
            if (side != owner || cur == 0)
            {
                health_state->saved = (cur);
                continue;
            }
            elapsed = match_control.session.progress.data.round_ticks;
            idx = elapsed < 2100 ? elapsed / 300 : 7;
            maximum = health_state->max;
            multiplier = actor_survival_recovery_weights[idx];
        }
        else
        {
            health_state->saved = (health_state->cur);
            continue;
        }
        cur = health_state->cur;
        result = (uint32)((sint32)maximum >> 8) * multiplier + cur;
        if (maximum < result)
            result = maximum;
        health_state->saved = (result);
    }
    return 0;
}

void actor_health_clear(uint32 pad)
{
    FUNCTION_MARKER(0x800517B0, "SLUS_004.02");
    ACTOR_HEALTH_STATE *health_state = &actor_health[pad];
    health_state->cur = (uint32)(0);
    health_state->saved = (uint32)(0);
    return;
}

uint32 actor_health_set_max(const ACTOR_IDENTITY *object)
{
    uint32 mode;
    sint32 side;
    uint32 val;
    uint32 idx;
    FUNCTION_MARKER(0x800516CC, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    const ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(object - actor_identity)];
    mode = match_control.session.mode;
    side = identity_object->side;
    switch (mode)
    {
        case 0:
            idx = match_control.session.human_count == 2 ? 3 : 8;
            val = actor_health_limits[idx];
            break;
        case 1:
            idx = match_control.session.variant.result.player[(uint32)side].half[1];
            val = actor_health_limits[idx];
            break;
        case 2:
            val = actor_health_limits[5];
            break;
        case 4:
            val = actor_health_limits[3];
            break;
        case 5:
            val = actor_health_limits[7];
            break;
        case 6:
            val = actor_health_limits[2];
            break;
        case 8:
            val = combat_object->ai_enabled ? 0 : actor_health_limits[8];
            break;
        default:
            val = actor_health_limits[8];
            break;
    }
    actor_health[(uint32)(object - actor_identity)].max = (val);
    return val;
}

uint32 actor_health_apply_damage(const ACTOR_IDENTITY *actor)
{
    const ACTOR_IDENTITY *opponent;
    const ACTOR_ANIMATION_RECORD *animation;
    const uint16 *reaction;
    uint32 bonus, total = 0, row, val, side, gate, health, maximum, score = 0, result;
    FUNCTION_MARKER(0x8004439C, "SLUS_004.02");
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(actor - actor_identity)];
    ACTOR_HIT_RESULT *rec;
    const ACTOR_HIT_RESULT *sel;
    ACTOR_HEALTH_STATE *health_state = &actor_health[(uint32)(actor - actor_identity)];
    opponent = &actor_identity[actor_select_peer_slot(actor)];
    bonus = actor_compute_event_damage(actor);
    for (row = 0; row < 2; ++row)
    {
        rec = &actor_contact_state.result[(uint32)(actor - actor_identity)][row];
        if (rec->flags[ACTOR_HIT_ACTIVE])
        {
            side = rec->flags[ACTOR_HIT_SOURCE];
            combat_actor->force_input_orientation = (uint8)0;
            opponent = &actor_identity[side];
            actor_update_facing(actor, opponent);
            actor_contact_classify_hit(actor, opponent, rec);
            actor_contact_compute_damage(actor, opponent, rec);
            total += (uint32)(sint16)rec->damage;
        }
    }
    if (combat_actor->contact_pending)
    {
        sel = actor_contact_select_result(actor);
        actor_contact_state.sel_result[(uint32)(actor - actor_identity)] = sel;
        actor_contact_apply_result(actor, sel);
        if (match_control.session.mode == 5)
        {
            side = (uint32)(actor - actor_identity);
            if (round_state.training_hit_override[side] && !motion_control_actor->alternate_pose && combat_actor->hit)
                combat_actor->counter_hit = (uint8)1;
        }
        actor_contact_accept_attack_delta(actor, opponent);
        if (match_control.session.mode == 7 && ball_control.events.ball_damage)
        {
            animation = actor_motion_animation_rec(&actor_motion.playback[2].animation);
            reaction = actor_motion_animation_reaction(animation);
        }
        else if (combat_actor->received_special_hit)
        {
            reaction = actor_motion_special_hit_reaction();
        }
        else
        {
            uint32 range_hit = combat_actor->range_hit;
            animation = actor_motion_animation_rec(&actor_motion.playback[(uint32)(opponent - actor_identity)].animation);
            if (range_hit)
                reaction = actor_motion_range_reaction(animation_record_field(animation, contact_limit_idx));
            else
                reaction = actor_motion_animation_reaction(animation);
        }
        transition_actor->damage_resource = reaction;
    }
    gate = round_state.finish_result;
    health = health_state->cur;
    if (!gate && !match_control.damage_disabled)
        health_state->cur = (health - ((bonus + total) << 16));
    if (match_control.session.mode == 7 && (uint32)(opponent - actor_identity) != 2)
        health_state->cur = (health);
    val = health_state->cur;
    if ((sint32)val < 0)
    {
        health_state->cur = (0);
        val = health_state->cur;
    }
    maximum = health_state->max;
    if ((sint32)maximum < (sint32)val)
        health_state->cur = (maximum);
    if (!health_state->cur && health)
        combat_actor->knocked_out = (uint8)1;
    if (combat_actor->knocked_out)
    {
        sel = actor_contact_state.sel_result[(uint32)(actor - actor_identity)];
        if (sel->flags[ACTOR_HIT_CHIP])
        {
            combat_actor->guarded = (uint8)0;
            combat_actor->hit = (uint8)1;
        }
    }
    if (combat_actor->contact_pending)
    {
        sel = actor_contact_state.sel_result[(uint32)(actor - actor_identity)];
        actor_contact_emit_hit(actor, sel, ((sint32)(sint16)total));
    }
    if (combat_actor->knocked_out && !round_state.replay_start_recorded)
    {
        if (match_control.session.mode == 8)
            goto mode_eight;
        replay_set_actor_cursor(opponent);
        round_state.replay_start_recorded = (1);
    }
    if (match_control.session.mode != 8)
    {
        result = 8;
        goto finish;
    }
mode_eight:
    result = combat_actor->ai_enabled;
    if (!result)
        goto finish;
    if (combat_actor->contact_pending)
    {
        for (row = 0; row < 2; ++row)
        {
            rec = &actor_contact_state.result[(uint32)(actor - actor_identity)][row];
            if (rec->flags[ACTOR_HIT_ACTIVE])
            {
                side = rec->flags[ACTOR_HIT_SOURCE];
                opponent = &actor_identity[side];
                const ACTOR_IDENTITY *primary = force_primary_actor();
                if (opponent == primary || actor_combat[(uint32)(opponent - actor_identity)].special_hit)
                    score += (uint32)(sint16)rec->base_damage;
            }
        }
    }
    if ((sint32)bonus > 0)
        score += bonus * 2;
    result = 0x800B0000;
    if (score)
    {
        val = force_run.score;
        force_run.score = (val + score * 10);
    }
finish:
    combat_actor->event_damage = ((uint16)bonus);
    return result;
}

static uint32 actor_sin_angle16_scaled(uint32 angle)
{
    sint32 val;
    FUNCTION_MARKER(0x8002A194, "SLUS_004.02");
    val = rsin((((angle >> 3) & 0x1FFE)) >> 1);
    if (val >= 4096)
        val = 4095;
    if (val < -4095)
        val = -4095;
    return (val * 8);
}

static uint32 actor_cos_angle16_scaled(uint32 angle)
{
    sint32 val;
    FUNCTION_MARKER(0x8002A1DC, "SLUS_004.02");
    val = rcos((((angle >> 3) & 0x1FFE)) >> 1);
    if (val >= 4096)
        val = 4095;
    if (val < -4095)
        val = -4095;
    return (val * 8);
}

static uint32 actor_clamp_turn_step(uint32 val, uint32 bound)
{
    sint32 input = (sint16)val;
    FUNCTION_MARKER(0x800408C0, "SLUS_004.02");
    if (input < 0)
    {
        bound = 0 - bound;
        if (input < (sint32)bound)
            return (sint32)(sint16)bound;
    }
    else if ((sint32)bound < input)
        return (sint32)(sint16)bound;
    return input;
}

static uint32 actor_limit_turn_accumulation(uint32 first, uint32 second, uint32 limit)
{
    sint32 x = (sint16)first;
    sint32 y = (sint16)second;
    sint32 mag;
    uint32 result;
    FUNCTION_MARKER(0x80040904, "SLUS_004.02");
    if (y < 0)
        y = -y;
    mag = x < 0 ? -x : x;
    if ((sint32)limit >= y + mag)
        return 0;
    result = (sint32)(sint16)(limit - (uint32)y);
    return x < 0 ? 0 - result : result;
}

uint32 actor_update_physics(const ACTOR_IDENTITY *actor)
{
    ACTOR_RENDER_ACTOR *render_actor = &actor_render_state.actor[(uint32)(actor - actor_identity)];
    ACTOR_INPUT_SAMPLES *samples = &actor_input_state.samples[(uint32)(actor - actor_identity)];
    const ACTOR_IDENTITY *opponent;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 sample_idx;
    uint32 state, val, other, x, z, vx, vz;
    uint32 product, mag, side, old_x, old_z;
    ACTOR_ROOT_REMAINDER *remainder;
    uint32 count, raw_count, angle, root, step, result, limit, heading;
    sint32 frame, start, distance, vertical, mode, identity, movement, duration;
    sint32 signed_count, difference, speed, roll, category, extra;
    FUNCTION_MARKER(0x8003F098, "SLUS_004.02");
    ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    ACTOR_HEALTH_STATE *health_state = &actor_health[(uint32)(actor - actor_identity)];
    opponent = actor_select_peer(actor);
    combat_actor->soft_landing = (uint8)0;
    combat_actor->hard_landing = (uint8)0;
    combat_actor->reaction_locked = (uint8)0;
    actor_update_facing(actor, opponent);
    state = motion_control_actor->approach_mode;
    if (state == 1)
    {
        animation = actor_motion_pose_rec(actor);
        frame = (sint16)motion_playback_actor->frame;
        start = animation_record_field(animation, secondary_kind);
        if (frame >= start)
        {
            duration = animation_record_field(animation, airborne_last_frame) - frame;
            if (!duration)
                duration = 1;
            motion_control_actor->approach_mode = (uint8)2;
            val = actor_contact_state.first_actor_distance;
            if (val >= 3073)
                val = 3072;
            val -= 500;
            mag = (sint16)((sint32)val / duration);
            heading = (sint16)transform_actor->facing[0].axis;
            product = mag * actor_sin_angle16_scaled(heading);
            heading = (sint16)transform_actor->facing[0].axis;
            motion_playback_actor->approach_dx = ((sint32)product / 32767);
            product = mag * actor_cos_angle16_scaled(heading);
            motion_control_actor->pos_change_kind = (uint8)2;
            motion_playback_actor->approach_dz = ((sint32)product / 32767);
        }
    }
    else if (state == 2)
    {
        x = transform_actor->pos[0];
        z = transform_actor->pos[2];
        vz = motion_playback_actor->approach_dz;
        vx = motion_playback_actor->approach_dx;
        transform_actor->pos[2] = (z + vz);
        animation = actor_motion_pose_rec(actor);
        transform_actor->pos[0] = (x + vx);
        frame = (sint16)motion_playback_actor->frame;
        if (frame >= animation_record_field(animation, airborne_last_frame))
        {
            x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
            motion_control_actor->approach_mode = (uint8)0;
            motion_playback_actor->approach_dx = (0);
            motion_playback_actor->approach_dz = (0);
            transform_actor->pos[0] = (x);
            transform_actor->pos[2] = (z);
        }
    }
    if ((sint16)motion_control_actor->velocity_active && (!(sint16)motion_playback_actor->special_pose || (sint16)actor_identity[(uint32)(opponent - actor_identity)].motion_character != 14))
    {
        heading = (sint16)transform_actor->facing[0].axis;
        count = motion_control_actor->velocity_y;
        val = transform_actor->pos[1];
        vx = (sint16)motion_control_actor->velocity_x;
        vz = (sint16)motion_control_actor->velocity_z;
        count += 6;
        motion_control_actor->velocity_y = (uint16)count;
        x = transform_actor->pos[0];
        transform_actor->pos[1] = (val + (sint16)count);
        z = transform_actor->pos[2];
        transform_actor->pos[0] = (x + vx);
        transform_actor->pos[2] = (z + vz);
        result = actor_sin_angle16_scaled(heading + 0x8000);
        mag = (sint16)motion_control_actor->horizontal_speed;
        product = mag * result;
        heading = (sint16)transform_actor->facing[0].axis;
        motion_control_actor->velocity_x = (uint16)((sint32)product / 32767);
        result = actor_cos_angle16_scaled(heading + 0x8000);
        mag = (sint16)motion_control_actor->horizontal_speed;
        product = mag * result;
        vertical = (sint16)motion_control_actor->velocity_y;
        motion_control_actor->velocity_z = (uint16)((sint32)product / 32767);
        if (vertical > 0)
        {
            distance = (sint16)motion_control_actor->floor_height;
            val = transform_actor->pos[1];
            if ((sint32)val >= -distance)
            {
                if ((sint16)motion_control_actor->launch_mode == 1)
                    camera_start_shake(1);
                z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
                x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
                transform_actor->pos[2] = (z);
                mode = (sint16)motion_control_actor->launch_mode;
                transform_actor->pos[1] = (0);
                transform_actor->pos[0] = (x);
                if (mode == 5)
                    combat_actor->soft_landing = 1;
                else
                    combat_actor->hard_landing = 1;
                motion_control_actor->velocity_active = (uint16)0;
                motion_control_actor->pos_change_kind = (uint8)2;
            }
        }
    }
    else
    {
        animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        start = animation_record_field(animation, secondary_kind);
        if (start)
        {
            frame = (sint16)motion_playback_actor->frame;
            if (frame >= start - 1 && animation_record_field(animation, airborne_last_frame) >= frame)
            {
                distance = (sint16)animation_record_field(animation, airborne_step);
                side = (uint32)(actor - actor_identity);
                if (distance)
                {
                    heading = (sint16)transform_actor->angle[1];
                    old_x = transform_actor->pos[0];
                    old_z = transform_actor->pos[2];
                    product = (uint32)distance * actor_sin_angle16_scaled(heading);
                    remainder = &actor_root_remainders[side];
                    val = remainder->x;
                    remainder->x = (val + (sint32)product / 32767);
                    heading = (sint16)transform_actor->angle[1];
                    product = (uint32)distance * actor_cos_angle16_scaled(heading);
                    val = remainder->z;
                    remainder->z = (val + (sint32)product / 32767);
                    val = remainder->x;
                    x = transform_actor->pos[0];
                    transform_actor->pos[0] = (x - (uint32)((sint32)val >> 8));
                    val = remainder->z;
                    z = transform_actor->pos[2];
                    x = transform_actor->pos[0];
                    transform_actor->pos[2] = (z - (uint32)((sint32)val >> 8));
                    val = remainder->x;
                    remainder->x = (val + ((x - old_x) << 8));
                    z = transform_actor->pos[2];
                    val = remainder->z;
                    remainder->z = (val + ((z - old_z) << 8));
                }
            }
        }
    }
    if ((sint16)identity_actor->character == 17 && motion_control_actor->alternate_pose && !(sint16)motion_control_actor->vertical_mode)
    {
        if (combat_actor->airborne)
        {
            val = actor_pose_root[(uint32)(actor - actor_identity)].word[6] + 128;
            if ((sint32)val < 0)
                transform_actor->pos[1] = ((sint32)val >> 1);
        }
        else
        {
            transform_actor->pos[1] = (0);
        }
    }
    mode = (match_control.session.mode);
    identity = identity_actor->side;
    if (mode == 7)
    {
        const BALL_PLAYER_CONTROL *ball_player = &ball_control.player[(uint32)identity];
        if (ball_player->speed)
        {
            frame = (sint16)motion_playback_actor->frame;
            start = ball_player->first_frame;
            if (frame >= start && ball_player->last_frame >= frame)
            {
                heading = (sint16)transform_actor->facing[0].axis;
                angle = (sint16)ball_player->heading_offset;
                result = actor_sin_angle16_scaled(heading + angle);
                mag = ball_player->speed;
                product = mag * result;
                x = transform_actor->pos[0];
                transform_actor->pos[0] = (x + (sint32)product / 32767);
                heading = (sint16)transform_actor->facing[0].axis;
                angle = (sint16)ball_player->heading_offset;
                result = actor_cos_angle16_scaled(heading + angle);
                mag = ball_player->speed;
                product = mag * result;
                z = transform_actor->pos[2];
                transform_actor->pos[2] = (z + (sint32)product / 32767);
            }
        }
    }
    if (!combat_actor->airborne)
        motion_control_actor->airborne_motion = (uint16)0;
    signed_count = (sint16)combat_actor->rotation_ticks;
    count = combat_actor->rotation_ticks;
    if (signed_count)
    {
        angle = transform_actor->facing[0].heading;
        val = combat_actor->rotation_step;
        combat_actor->rotation_ticks = (uint16)(count - 1);
        angle += val;
        mode = (sint16)motion_playback_actor->mode;
        transform_actor->facing[0].heading = (uint16)angle;
        if (mode == 1)
            transform_actor->angle[1] = (uint16)angle;
    }
    if (motion_control_actor->approach_target_pending == 1)
    {
        z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
        val = motion_control_actor->target_z;
        x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
        motion_control_actor->approach_target_pending = (uint8)0;
        z -= val;
        x -= motion_control_actor->target_x;
        angle = geometry_dir_angle16(z, x);
        product = x * x + z * z;
        combat_actor->movement_heading = (uint16)angle;
        combat_actor->movement_ticks = (uint16)16;
        root = geometry_integer_sqrt(product);
        duration = (sint16)combat_actor->movement_ticks;
        val = duration ? (uint32)((sint64)(sint32)root / duration) : ((sint32)root < 0 ? 1 : 0xFFFFFFFF);
        heading = (sint16)combat_actor->movement_heading;
        combat_actor->movement_step = (uint16)val;
        product = root * actor_sin_angle16_scaled(heading + 0x8000);
        heading = (sint16)combat_actor->movement_heading;
        x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
        transform_actor->pos[0] = (x - (sint32)product / 32767);
        product = root * actor_cos_angle16_scaled(heading + 0x8000);
        z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
        transform_actor->pos[2] = (z - (sint32)product / 32767);
    }
    signed_count = (sint16)combat_actor->movement_ticks;
    count = combat_actor->movement_ticks;
    movement = 0;
    if (signed_count > 0)
    {
        movement = (sint16)combat_actor->movement_step;
        combat_actor->movement_ticks = (uint16)(count - 1);
    }
    signed_count = (sint16)combat_actor->movement_script_ticks;
    count = combat_actor->movement_script_ticks;
    if (signed_count > 0)
    {
        const sint16 *movement_script = combat_actor->movement_script;
        extra = (sint16)combat_actor->push_bonus;
        combat_actor->movement_script_ticks = (uint16)(count - 1);
        distance = *movement_script;
        combat_actor->movement_script = movement_script + 1;
        movement = ((uint32)movement + (uint32)distance);
        if (extra > 0)
            movement = ((uint32)movement + extra * 40 + 10);
    }
    if (movement)
    {
        heading = (sint16)combat_actor->movement_heading;
        product = (uint32)movement * actor_sin_angle16_scaled(heading);
        heading = (sint16)combat_actor->movement_heading;
        x = transform_actor->pos[0];
        transform_actor->pos[0] = (x + (sint32)product / 32767);
        product = (uint32)movement * actor_cos_angle16_scaled(heading);
        z = transform_actor->pos[2];
        transform_actor->pos[2] = (z + (sint32)product / 32767);
    }
    state = motion_control_actor->turn_mode;
    switch (state)
    {
        case 0:
            transform_actor->facing[0].heading = (transform_actor->angle[1]);
            break;
        case 1:
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            count = animation_record_field(animation, attack_first_frame);
            raw_count = motion_playback_actor->frame;
            duration = (sint16)(count + 1 - raw_count);
            if (duration <= 0)
                duration = 1;
            angle = transform_actor->facing[0].movement_heading;
            val = transform_actor->facing[0].heading;
            difference = (sint16)(angle - val);
            step = actor_clamp_turn_step((sint16)(difference / duration), 5461);
            result = actor_limit_turn_accumulation((sint16)step, (sint16)transform_actor->turn_accumulator, 32767);
            if ((sint16)result)
            {
                motion_control_actor->turn_mode = (uint8)6;
                step = result;
            }
            angle = transform_actor->facing[0].heading;
            val = transform_actor->turn_accumulator;
            angle += step;
            transform_actor->facing[0].heading = (uint16)angle;
            transform_actor->angle[1] = (uint16)angle;
            goto finish_turn;
        case 2:
        case 3:
            if ((sint16)actor_combat[(uint32)(opponent - actor_identity)].turn_lock_ticks && motion_control_actor->active_seg_count && (sint16)motion_playback_actor->animation_age < 9)
                goto locked_turn;
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            count = animation_record_field(animation, attack_first_frame);
            raw_count = motion_playback_actor->frame;
            duration = (sint16)(count + 1 - raw_count);
            if (duration <= 0)
                duration = 1;
            speed = combat_actor->airborne ? 1 : ((sint16)motion_playback_actor->animation_age >= 8 ? 14 : 3);
            limit = speed * 65535 / 360;
            if (motion_control_actor->turn_mode == 3)
                limit = (sint16)limit >> 1;
            angle = transform_actor->facing[0].axis;
            val = transform_actor->facing[0].heading;
            difference = (sint16)(angle - val);
            step = actor_clamp_turn_step((sint16)(difference / duration), (sint16)limit);
            result = actor_limit_turn_accumulation((sint16)step, (sint16)transform_actor->turn_accumulator, 21845);
            goto update_turn;
        case 4:
            if ((sint16)combat_actor->rotation_ticks || ((sint16)actor_combat[(uint32)(opponent - actor_identity)].turn_lock_ticks && motion_control_actor->active_seg_count))
                break;
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            count = animation_record_field(animation, attack_first_frame);
            raw_count = motion_playback_actor->frame;
            duration = (sint16)(count + 1 - raw_count);
            if (duration <= 0)
                duration = 1;
            angle = transform_actor->facing[0].axis;
            val = transform_actor->facing[0].heading;
            difference = (sint16)(angle - val);
            val = difference / duration;
            speed = combat_actor->airborne ? 1 : ((sint16)motion_playback_actor->animation_age >= 8 ? 3 : 2);
            limit = speed * 65535 / 360;
            step = actor_clamp_turn_step((sint16)val, (sint16)limit);
            result = actor_limit_turn_accumulation((sint16)step, (sint16)transform_actor->turn_accumulator, 3640);
            goto update_turn;
        case 5:
            if ((sint16)actor_combat[(uint32)(opponent - actor_identity)].turn_lock_ticks && motion_control_actor->active_seg_count && (sint16)motion_playback_actor->animation_age < 9)
            {
            locked_turn:
                animation = actor_motion_animation_rec(&motion_playback_actor->animation);
                count = animation_record_field(animation, attack_first_frame);
                raw_count = motion_playback_actor->frame;
                val = count - raw_count;
                combat_actor->rotation_ticks = (uint16)val;
                if ((sint16)val <= 0)
                    combat_actor->rotation_ticks = (uint16)1;
                angle = transform_actor->facing[0].axis;
                val = transform_actor->facing[0].heading;
                duration = (sint16)combat_actor->rotation_ticks;
                difference = (sint16)(angle - val);
                val = duration ? (uint32)(difference / duration) : (difference < 0 ? 1 : 0xFFFFFFFF);
                combat_actor->rotation_step = (uint16)val;
                result = actor_clamp_turn_step((sint16)val, 2548);
                combat_actor->rotation_step = (uint16)result;
                motion_control_actor->turn_mode = (uint8)12;
                break;
            }
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            count = animation_record_field(animation, attack_first_frame);
            raw_count = motion_playback_actor->frame;
            duration = (sint16)(count + 1 - raw_count);
            if (duration <= 0)
                duration = 1;
            speed = combat_actor->airborne ? 4 : ((sint16)motion_playback_actor->animation_age >= 8 ? 100 : 3);
            angle = transform_actor->facing[0].axis;
            val = transform_actor->facing[0].heading;
            difference = (sint16)(angle - val);
            limit = speed * 65535 / 360;
            step = actor_clamp_turn_step((sint16)(difference / duration), (sint16)limit);
            result = actor_limit_turn_accumulation((sint16)step, (sint16)transform_actor->turn_accumulator, 38228);
        update_turn:
            if ((sint16)result)
            {
                motion_control_actor->turn_mode = (uint8)6;
                step = result;
            }
            angle = transform_actor->facing[0].heading;
            val = transform_actor->turn_accumulator;
            transform_actor->facing[0].heading = (uint16)(angle + step);
        finish_turn:
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            transform_actor->turn_accumulator = (uint16)(val + step);
            frame = (sint16)motion_playback_actor->frame;
            if (frame >= animation_record_field(animation, attack_first_frame))
                motion_control_actor->turn_mode = (uint8)6;
            break;
        case 6:
            if ((sint16)motion_playback_actor->power)
            {
                animation = actor_motion_animation_rec(&motion_playback_actor->animation);
                if (animation_record_field(animation, secondary_kind) && !combat_actor->airborne)
                {
                    frame = (sint16)motion_playback_actor->frame;
                    if (frame >= animation_record_field(animation, attack_last_frame))
                    {
                        combat_actor->rotation_ticks = (uint16)0;
                        combat_actor->rotation_step = (uint16)0;
                        break;
                    }
                }
            }
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            frame = (sint16)motion_playback_actor->frame;
            start = animation_record_field(animation, attack_first_frame);
            raw_count = motion_playback_actor->frame;
            if (start < frame && (frame - start) % 5 == 0 && (sint16)transform_actor->facing[0].mag < 21846)
            {
                duration = animation_record_field(animation, pose_frames) - frame;
                val = duration < 6 ? 5 : animation_record_field(animation, pose_frames) - raw_count;
                combat_actor->rotation_ticks = (uint16)val;
                duration = (sint16)combat_actor->rotation_ticks;
                if (duration < 0)
                {
                    combat_actor->rotation_ticks = (uint16)0;
                }
                else
                {
                    angle = transform_actor->facing[0].movement_heading;
                    val = transform_actor->facing[0].heading;
                    difference = (sint16)(angle - val);
                    val = duration ? (uint32)(difference / duration) : (difference < 0 ? 1 : 0xFFFFFFFF);
                    combat_actor->rotation_step = (uint16)val;
                    result = actor_clamp_turn_step((sint16)val, 546);
                    combat_actor->rotation_step = (uint16)result;
                }
            }
            break;
        case 7:
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            count = animation_record_field(animation, airborne_last_frame);
            if (!count)
                count = animation_record_field(animation, pose_frames);
            frame = (sint16)motion_playback_actor->frame;
            if ((sint32)count >= frame)
            {
                angle = transform_actor->facing[0].movement_heading;
                val = transform_actor->facing[0].heading;
                if (!count)
                    count = 1;
                product = (uint32)(sint16)(angle - val) * (uint32)frame;
                step = actor_clamp_turn_step((sint16)((sint32)product / (sint32)count), 910);
                angle = transform_actor->facing[0].heading;
                transform_actor->facing[0].heading = (uint16)(angle + step);
            }
            break;
        case 8:
            signed_count = (sint16)motion_playback_actor->animation_age;
            if (signed_count > 8)
                signed_count = 8;
            angle = transform_actor->facing[0].movement_heading;
            val = transform_actor->facing[0].heading;
            product = (uint32)(sint16)(angle - val) * (uint32)signed_count;
            step = actor_clamp_turn_step((sint16)((sint32)product / 8), 1820);
            angle = transform_actor->facing[0].heading;
            transform_actor->facing[0].heading = (uint16)(angle + step);
            break;
        case 9:
            if (actor_contact_state.first_actor_distance < 1200)
                break;
            x = motion_control_actor->root_origin_x;
            z = motion_control_actor->root_origin_z;
            vz = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
            vx = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            angle = geometry_dir_angle16(z - vz, x - vx);
            heading = transform_actor->angle[1];
            val = heading - angle;
            if (val & 0x8000)
                val = ~val;
            if ((val & 0xFFFF) >= 0x4000)
                angle -= 0x8000;
            heading = transform_actor->angle[1];
            frame = (sint16)motion_playback_actor->frame;
            product = (uint32)(sint16)(angle - heading) * (uint32)frame;
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            count = animation_record_field(animation, pose_frames);
            val = count ? (uint32)((sint32)product / (sint32)count) : ((sint32)product < 0 ? 1 : 0xFFFFFFFF);
            step = actor_clamp_turn_step((sint16)val, 1456);
            angle = transform_actor->angle[1] + step;
            transform_actor->angle[1] = (uint16)angle;
            motion_control_actor->root_delta_pending = (uint8)1;
            transform_actor->facing[0].heading = (uint16)angle;
            break;
        case 10:
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            frame = (sint16)motion_playback_actor->frame;
            if (animation_record_field(animation, pose_frames) < frame)
                break;
            roll = (sint16)transform_actor->root_offset[0];
            category = (sint16)identity_actor->character;
            if (category == 7 && (sint16)transform_actor->facing[0].quadrant == 2)
                difference = roll >= 0 ? -1820 : 1820;
            else
                difference = roll >= 0 ? 4551 : -4551;
            product = (uint32)difference * (uint32)frame;
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            count = animation_record_field(animation, pose_frames);
            val = count ? (uint32)((sint32)product / (sint32)count) : ((sint32)product < 0 ? 1 : 0xFFFFFFFF);
            angle = transform_actor->facing[0].movement_heading;
            motion_control_actor->root_delta_pending = (uint8)1;
            angle += val;
            transform_actor->angle[1] = (uint16)angle;
            transform_actor->facing[0].heading = (uint16)angle;
            break;
    }
    signed_count = (sint16)combat_actor->turn_lock_ticks;
    count = combat_actor->turn_lock_ticks;
    if (signed_count > 0)
        combat_actor->turn_lock_ticks = (uint16)(count - 1);
    signed_count = (sint16)combat_actor->hit_pause_ticks;
    count = combat_actor->hit_pause_ticks;
    if (signed_count > 0)
        combat_actor->hit_pause_ticks = (uint16)(count - 1);
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    frame = (sint16)motion_playback_actor->frame;
    start = animation_record_field(animation, attack_first_frame);
    if (frame < start || animation_record_field(animation, attack_last_frame) < frame)
        combat_actor->attack_seg_count = (uint8)0;
    else
    {
        const uint8 *script_header = actor_motion_script_view(animation_resource_payload_input(&motion_playback_actor->animation, animation_record_field(animation, special_script)), 3);
        XASSERT(script_header != NULL);
        uint32 segs = script_header[2];
        combat_actor->attack_seg_count = (uint8)(segs ? 2 : 1);
    }
    combat_actor->special_hit = (uint8)0;
    if (match_control.session.mode == 8)
    {
        if ((sint16)motion_playback_actor->mode < 0)
        {
            if (!combat_actor->ai_enabled)
                goto mode_eight_default;
            frame = (sint16)motion_playback_actor->frame;
            if (frame >= 11 && frame < animation_record_field(((const ACTOR_ANIMATION_RECORD *)actor_motion_animation_rec(&motion_playback_actor->animation)), pose_frames))
            {
                x = actor_contact_state.motion[(uint32)(identity_actor - actor_identity)].root_delta.v[0];
                product = x * x;
                x = actor_contact_state.motion[(uint32)(identity_actor - actor_identity)].root_delta.v[1];
                product += x * x;
                x = actor_contact_state.motion[(uint32)(identity_actor - actor_identity)].root_delta.v[2];
                product += x * x;
                result = geometry_integer_sqrt(product);
                if ((sint32)result >= 90)
                {
                    combat_actor->special_hit = (uint8)1;
                    motion_playback_actor->damage_class = (uint8)6;
                    motion_playback_actor->attack_mask = (uint16)0x607;
                    motion_playback_actor->power = (uint16)(((sint32)result >> 4) + 10);
                }
            }
        }
        if (!combat_actor->ai_enabled)
        {
        mode_eight_default:
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            if ((animation_record_field(animation, flags) >> 8) & 0x100)
            {
                state = combat_actor->animation_committed;
                combat_actor->special_hit = (uint8)1;
                motion_playback_actor->damage_class = (uint8)6;
                motion_playback_actor->attack_mask = (uint16)0x607;
                motion_playback_actor->power = (uint16)10;
                if (state)
                {
                    val = health_state->cur;
                    if ((sint32)val > 655360)
                        health_state->cur = (val - 655360);
                }
            }
        }
    }
    if ((sint16)motion_control_actor->vertical_mode)
    {
        combat_actor->airborne = (uint8)1;
    }
    else
    {
        animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        frame = (sint16)motion_playback_actor->frame;
        start = animation_record_field(animation, secondary_kind);
        combat_actor->airborne = (uint8)(frame >= start && animation_record_field(animation, airborne_last_frame) >= frame);
    }
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    frame = (sint16)motion_playback_actor->frame;
    if (frame == animation_record_field(animation, airborne_last_frame) && (sint16)motion_playback_actor->landing_timer == -1 && frame != 1 && motion_control_actor->pos_change_kind != 2)
    {
        if (motion_control_actor->reaction_active && (sint16)motion_control_actor->launch_mode != 5 && (motion_playback_actor->hit_height == 9 || (motion_playback_actor->properties & 4)))
            combat_actor->hard_landing = (uint8)1;
        else
            combat_actor->soft_landing = (uint8)1;
    }
    signed_count = (sint16)combat_actor->recovery_ticks;
    count = combat_actor->recovery_ticks;
    if (signed_count)
    {
        val = count - 1;
        combat_actor->recovery_ticks = (uint16)val;
        if ((sint16)val < 0)
            combat_actor->recovery_ticks = (uint16)0;
        if (combat_actor->hit)
            combat_actor->recovery_ticks = (uint16)0;
    }
    if ((sint16)combat_actor->recovery_ticks < 31)
    {
        signed_count = (sint16)combat_actor->reaction_ticks;
        count = combat_actor->reaction_ticks;
        if (signed_count)
        {
            sample_idx = samples->cursor;
            combat_actor->reaction_ticks = (uint16)(count - 1);
            val = samples->frames[sample_idx];
            extra = val & 0x20 ? 3 : (val & 0xF0 ? 1 : 0);
            val = combat_actor->reaction_ticks - extra;
            combat_actor->reaction_ticks = (uint16)val;
            if ((sint16)val < 0)
                combat_actor->reaction_ticks = (uint16)0;
        }
    }
    if ((sint16)motion_playback_actor->power)
    {
        animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        start = animation_record_field(animation, attack_first_frame);
        duration = start - 3;
        if (duration < 0)
            duration = 1;
        frame = (sint16)motion_playback_actor->frame;
        if (frame >= duration && frame <= start)
            combat_actor->reaction_locked = (uint8)1;
    }
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    if ((animation_record_field(animation, flags) >> 8) & 4)
        combat_actor->reaction_locked = (uint8)1;
    if ((sint16)identity_actor->character == 17 && (sint16)actor_identity[(uint32)(opponent - actor_identity)].character != 17)
        combat_actor->reaction_locked = (uint8)1;
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    if ((animation_record_field(animation, flags) >> 8) & 0x40)
    {
        sample_idx = samples->cursor;
        val = samples->frames[sample_idx];
        state = combat_actor->guard_enabled;
        val &= 15;
        if (state ? val == 4 || val == 5 : val == 4)
        {
            motion_playback_actor->properties = (0x1052);
            motion_playback_actor->guard_mask = (uint16)((uint16)motion_playback_actor->properties & 0x18);
        }
        else if (state ? val == 1 || val == 2 : val == 1)
        {
            motion_playback_actor->properties = (0x2829);
            motion_playback_actor->guard_mask = (uint16)((uint16)motion_playback_actor->properties & 0x18);
        }
    }
    else if (motion_control_actor->pose_variant)
    {
        sample_idx = samples->cursor;
        val = samples->frames[sample_idx] & 15;
        if (val == 4 || val == 1)
        {
            motion_playback_actor->properties = (val == 4 ? 0x1052 : 0x2829);
            motion_playback_actor->guard_mask = (uint16)((uint16)motion_playback_actor->properties & 0x18);
        }
        else
        {
            val = (sint16)(uint16)animation_record_field(animation, action_flags);
            motion_playback_actor->properties = (val);
            other = (uint16)motion_playback_actor->properties;
            val = motion_playback_actor->properties;
            motion_playback_actor->guard_mask = (uint16)(other & 0x18);
            if ((val & 0x100) && !combat_actor->guard_enabled)
            {
                other = motion_playback_actor->guard_mask;
                motion_playback_actor->properties = (val & 0xFFFFFFE7);
                motion_playback_actor->guard_mask = (uint16)(other & 0xFFE7);
            }
        }
    }
    if (combat_actor->airborne || (sint16)transform_actor->facing[0].mag >= 0x4000)
        motion_playback_actor->guard_mask = (uint16)0;
    else
        motion_playback_actor->guard_mask = (uint16)((uint16)motion_playback_actor->properties & 0x18);
    actor_motion_adjust_pose_mode(actor);
    if (combat_actor->hit)
    {
        actor_render_set_alternate_tex_target(actor, 10);
    }
    else if (!motion_control_actor->effect_active)
    {
        if (combat_actor->animation_committed)
        {
            if ((sint16)motion_playback_actor->power)
                goto animation_threshold;
            if (!motion_control_actor->alternate_pose && round_is_active())
                actor_render_set_default_tex_target(actor, 10);
        }
        if ((sint16)motion_playback_actor->power)
        {
        animation_threshold:
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            frame = (sint16)motion_playback_actor->frame;
            if (animation_record_field(animation, attack_first_frame) - frame < 8)
                actor_render_set_default_tex_target(actor, 10);
        }
    }
    render_actor->sequence_active = (uint8)(!motion_control_actor->alternate_pose && combat_actor->airborne);
    if (combat_actor->hit || actor_combat[(uint32)(opponent - actor_identity)].hit)
    {
        combat_actor->counter_window_ticks = (uint16)0;
    }
    else if ((sint16)combat_actor->counter_window_ticks)
    {
        other = motion_playback_actor->guard_mask & 0xFFE7;
        val = combat_actor->counter_window_ticks - 1;
        combat_actor->counter_window_ticks = (uint16)val;
        motion_playback_actor->guard_mask = (uint16)other;
        if ((sint16)val < 0)
            combat_actor->counter_window_ticks = (uint16)0;
    }
    if (combat_actor->airborne)
        combat_actor->push_bonus_ticks = (uint16)0;
    signed_count = (sint16)combat_actor->push_bonus_ticks;
    count = combat_actor->push_bonus_ticks;
    combat_actor->push_bonus_ticks = (uint16)(signed_count > 0 ? count - 1 : 0);
    if (!(sint16)combat_actor->push_bonus_ticks)
        combat_actor->push_bonus = (uint16)0;
    if (match_control.session.mode == 8)
        combat_actor->force_ai_active = (uint8)(combat_actor->ai_enabled || combat_actor->force_input_orientation);
    result = combat_actor->active;
    if (result)
    {
        result = combat_actor->hard_landing;
        if (result)
        {
            ground_effects_emit(&actor_pose_root[(uint32)(actor - actor_identity)].word[5]);
            result = camera_start_shake(0);
        }
    }
    return result;
}

uint32 actor_update_contact_frame(uint32 count)
{
    uint32 flags[3] = {0, 0, 0};
    uint32 idx;
    sint32 first;
    FUNCTION_MARKER(0x80043684, "SLUS_004.02");
    for (idx = 0; (sint32)idx < (sint32)count; ++idx)
    {
        const ACTOR_IDENTITY *actor = &actor_identity[idx];
        flags[idx] = actor_render_state.actor[(uint32)(actor - actor_identity)].scr.x >= 401;
        if (match_control.session.mode == 8 && actor_combat[(uint32)(actor - actor_identity)].ai_enabled)
        {
            uint32 side = ((uint32)(actor - actor_identity) - 1) & 1;
            uint32 blocked = 0;
            if ((sint16)force_enemies[side].phase == 1)
                blocked = force_script.end_active == 0;
            flags[idx] |= blocked;
        }
    }
    for (first = (count - 1); first > 0; --first)
    {
        sint32 second;
        for (second = first - 1; second >= 0; --second)
        {
            uint32 first_x = actor_pose_root[first].word[5];
            uint32 second_x = actor_pose_root[second].word[5];
            uint32 first_z = actor_pose_root[first].word[7];
            uint32 second_z = actor_pose_root[second].word[7];
            uint32 dx = first_x - second_x;
            uint32 dz = first_z - second_z;
            CONTACT_PAIR *pair = actor_contact_pair(first, (uint32)second);
            uint32 distance = geometry_integer_sqrt(dx * dx + dz * dz);
            uint32 angle;
            pair->distance = (distance);
            pair->dx = (dx);
            pair->dz = (dz);
            angle = geometry_dir_angle16(dz, dx);
            pair->angle = (uint16)angle;
        }
    }
    for (idx = 0; (sint32)idx < (sint32)count; ++idx)
    {
        const ACTOR_IDENTITY *actor = &actor_identity[idx];
        uint32 x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
        uint32 z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
        uint32 identity = (uint32)(actor - actor_identity);
        uint32 opponent_idx;
        const ACTOR_IDENTITY *opponent;
        CONTACT_PAIR *pair;
        uint32 distance;
        uint32 val;
        uint32 angle;
        actor_combat[(uint32)(actor - actor_identity)].saved_origin_x = (x);
        actor_combat[(uint32)(actor - actor_identity)].saved_origin_z = (z);
        opponent_idx = actor_select_peer_slot(actor);
        pair = actor_contact_pair(identity, opponent_idx);
        distance = (pair->distance);
        actor_combat[(uint32)(actor - actor_identity)].contact_distance = (distance);
        opponent = actor_select_peer(actor);
        distance = (pair->distance);
        val = actor_adjust_contact_distance(actor, opponent, distance);
        actor_combat[(uint32)(actor - actor_identity)].adjusted_distance = (val);
        val = (pair->dx);
        actor_combat[(uint32)(actor - actor_identity)].contact_dx = (val);
        val = (pair->dz);
        actor_combat[(uint32)(actor - actor_identity)].contact_dz = (val);
        angle = pair->angle;
        if ((sint32)opponent_idx >= (sint32)identity)
            angle -= 0x8000;
        if (actor_combat[(uint32)(actor - actor_identity)].force_input_orientation || flags[opponent_idx])
        {
            sint32 distance_angle = 180 - (sint16)actor_render_state.actor[(uint32)(actor - actor_identity)].scr.x;
            if (distance_angle < 0)
                distance_angle = -distance_angle;
            distance_angle = 180 - distance_angle;
            if (distance_angle < 0)
                distance_angle = -distance_angle;
            val = (uint32)distance_angle * 10;
            angle = actor_combat[(uint32)(actor - actor_identity)].forced_input_flip ? 0xC000 : 0x4000;
            actor_transform[(uint32)(actor - actor_identity)].facing[0].axis = ((uint16)angle);
            actor_combat[(uint32)(actor - actor_identity)].contact_distance = (val);
            actor_combat[(uint32)(actor - actor_identity)].contact_dx = (val);
            actor_combat[(uint32)(actor - actor_identity)].contact_dz = (0);
        }
        else
            actor_transform[(uint32)(actor - actor_identity)].facing[0].axis = ((uint16)angle);
    }
    actor_contact_state.first_actor_distance = actor_combat[0].contact_distance;
    return 0x800B0000;
}

uint32 actor_reset_body_contacts(void)
{
    uint32 count;
    uint32 row;
    const ACTOR_IDENTITY *actor;
    uint32 opponent;
    FUNCTION_MARKER(0x80043CA8, "SLUS_004.02");
    count = match_control.session.mode - 7 < 2 ? 3 : 2;
    for (row = 0; row < count; ++row)
    {
        actor = &actor_identity[row];
        actor_combat[(uint32)(actor - actor_identity)].body_contact = (uint8)0;
        actor_combat[(uint32)(actor - actor_identity)].body_locked = (uint8)0;
        actor_combat[(uint32)(actor - actor_identity)].contact_actor[2] = (uint8)0;
        actor_combat[(uint32)(actor - actor_identity)].contact_actor[1] = (uint8)0;
        actor_combat[(uint32)(actor - actor_identity)].contact_actor[0] = (uint8)0;
    }
    for (row = 0; row < count; ++row)
    {
        actor = &actor_identity[row];
        if ((sint16)actor_motion.playback[(uint32)(actor - actor_identity)].mode)
        {
            opponent = actor_routing[(uint32)(actor - actor_identity)].flagged_peer;
            actor_combat[(uint32)(actor - actor_identity)].body_locked = (uint8)1;
            actor_combat[opponent].body_locked = 1;
        }
    }
    return 0;
}

static uint32 actor_reset_contact_pos(const ACTOR_IDENTITY *object)
{
    uint32 first;
    uint32 second;
    FUNCTION_MARKER(0x80042F1C, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_object = &actor_transform[(uint32)(object - actor_identity)];
    ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(object - actor_identity)];
    first = transform_object->pos[0];
    second = transform_object->pos[2];
    combat_object->contact_dz = (1000);
    combat_object->contact_dx = (1000);
    combat_object->contact_distance = (1000);
    combat_object->saved_origin_x = (first);
    combat_object->saved_origin_z = (second);
    return 1000;
}

void actor_reset_hit_reaction(const ACTOR_IDENTITY *object)
{
    FUNCTION_MARKER(0x80044FC8, "SLUS_004.02");
    ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(object - actor_identity)];
    combat_object->damage_mag = (uint16)0;
    combat_object->range_hit = (uint8)0;
    combat_object->guarded = (uint8)0;
    combat_object->hit = (uint8)0;
    combat_object->counter_hit = (uint8)0;
    combat_object->knocked_out = (uint8)0;
}

static uint32 actor_compute_event_damage(const ACTOR_IDENTITY *actor)
{
    uint32 kind;
    uint32 val;
    uint32 result = 0;
    sint32 active;
    FUNCTION_MARKER(0x800449B4, "SLUS_004.02");
    kind = actor_combat[(uint32)(actor - actor_identity)].damage_event_kind;
    if (kind == 2)
    {
        active = (sint16)actor_combat[(uint32)(actor - actor_identity)].script_damage;
        val = actor_combat[(uint32)(actor - actor_identity)].script_damage;
        if (!active)
            val = actor_motion.playback[(uint32)(actor - actor_identity)].power;
        result = (sint32)(sint16)val;
        kind = actor_combat[(uint32)(actor - actor_identity)].damage_event_kind;
    }
    if (kind == 3)
    {
        active = (sint16)actor_combat[(uint32)(actor - actor_identity)].script_damage;
        val = actor_combat[(uint32)(actor - actor_identity)].script_damage;
        if (!active)
            val = actor_motion.playback[(uint32)(actor - actor_identity)].power;
        result -= (uint32)(sint32)(sint16)val;
    }
    if ((sint16)actor_motion.playback[(uint32)(actor - actor_identity)].mode < 0)
    {
        actor = actor_select_peer(actor);
        kind = actor_combat[(uint32)(actor - actor_identity)].damage_event_kind;
        if (kind == 1)
        {
            active = (sint16)actor_combat[(uint32)(actor - actor_identity)].script_damage;
            val = actor_combat[(uint32)(actor - actor_identity)].script_damage;
            if (!active)
                val = actor_motion.playback[(uint32)(actor - actor_identity)].power;
            result += (uint32)(sint32)(sint16)val;
        }
    }
    return result;
}

uint32 actor_select_peer_slot(const ACTOR_IDENTITY *object)
{
    FUNCTION_MARKER(0x80045BB8, "SLUS_004.02");
    const ACTOR_ROUTING *routing_object = &actor_routing[(uint32)(object - actor_identity)];
    const ACTOR_MOTION_CONTROL *motion_control_object = &actor_motion.control[(uint32)(object - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(object - actor_identity)];
    if (combat_object->flagged)
        return routing_object->flagged_peer;
    if (motion_control_object->reaction_active)
        return routing_object->reaction_peer;
    if (combat_object->attack_connected)
        return routing_object->connected_peer;
    return routing_object->default_peer;
}

const ACTOR_IDENTITY *actor_select_peer(const ACTOR_IDENTITY *object)
{
    uint32 actor;
    FUNCTION_MARKER(0x80045C18, "SLUS_004.02");
    const ACTOR_ROUTING *routing_object = &actor_routing[(uint32)(object - actor_identity)];
    const ACTOR_MOTION_CONTROL *motion_control_object = &actor_motion.control[(uint32)(object - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(object - actor_identity)];
    if (combat_object->flagged)
        actor = routing_object->flagged_peer;
    else if (motion_control_object->reaction_active)
        actor = routing_object->reaction_peer;
    else if (combat_object->attack_connected)
        actor = routing_object->connected_peer;
    else
        actor = routing_object->default_peer;
    return &actor_identity[actor];
}

uint32 actor_update_facing(const ACTOR_IDENTITY *object, const ACTOR_IDENTITY *opponent)
{
    uint32 angle;
    uint32 other_angle;
    uint32 difference;
    uint32 quadrant;
    uint32 result;
    FUNCTION_MARKER(0x80043A94, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_opponent = &actor_transform[(uint32)(opponent - actor_identity)];
    ACTOR_TRANSFORM *transform_object = &actor_transform[(uint32)(object - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(object - actor_identity)];
    if (combat_object->force_input_orientation)
    {
        angle = combat_object->forced_input_flip ? (uint32)-16384 : 16384;
        transform_object->facing[1].axis = ((uint16)(angle - 32768));
        transform_object->facing[1].heading = ((uint16)(angle - 32768));
        transform_object->facing[0].axis = ((uint16)angle);
        difference = 0;
    }
    else
    {
        uint32 other_x = actor_pose_root[(uint32)(opponent - actor_identity)].word[5];
        uint32 other_z = actor_pose_root[(uint32)(opponent - actor_identity)].word[7];
        uint32 own_z = actor_pose_root[(uint32)(object - actor_identity)].word[7];
        uint32 own_x = actor_pose_root[(uint32)(object - actor_identity)].word[5];
        angle = geometry_dir_angle16(other_z - own_z, other_x - own_x);
        transform_object->facing[0].axis = ((uint16)angle);
        transform_object->facing[1].axis = ((uint16)(angle - 32768));
        other_angle = transform_opponent->facing[0].heading;
        angle = transform_object->facing[1].axis;
        transform_object->facing[1].heading = ((uint16)other_angle);
        difference = other_angle - angle;
    }
    transform_object->facing[1].delta = ((uint16)difference);
    angle = transform_object->facing[0].heading;
    other_angle = transform_object->facing[0].axis;
    difference = angle - other_angle;
    quadrant = ((difference + 8192) & 0xFFFF) >> 14;
    transform_object->facing[0].delta = ((uint16)difference);
    transform_object->facing[0].quadrant = ((uint16)quadrant);
    angle = transform_object->facing[1].heading;
    other_angle = transform_object->facing[1].axis;
    difference = angle - other_angle;
    quadrant = ((difference + 8192) & 0xFFFF) >> 14;
    transform_object->facing[1].delta = ((uint16)difference);
    transform_object->facing[1].quadrant = ((uint16)quadrant);
    difference = transform_object->facing[0].delta;
    transform_object->facing[0].mag = ((uint16)((difference & 0x8000) ? ~difference : difference));
    difference = transform_object->facing[1].delta;
    transform_object->facing[1].mag = ((uint16)((difference & 0x8000) ? ~difference : difference));
    result = combat_object->contact_distance < 513;
    if (!result)
    {
        uint32 mag = transform_object->facing[0].mag;
        angle = transform_object->facing[0].axis;
        if (mag >= 16384)
            angle -= 32768;
        transform_object->facing[0].movement_heading = ((uint16)angle);
        mag = transform_object->facing[1].mag;
        result = transform_object->facing[1].axis;
        if (mag >= 16384)
            result -= 32768;
        transform_object->facing[1].movement_heading = ((uint16)result);
    }
    return result;
}

uint32 actor_constrain_pos(const ACTOR_IDENTITY *actor)
{
    uint32 correction[3] = {0, 0, 0};
    ACTOR_TRANSFORM *world;
    const ACTOR_IDENTITY *opponent, *owner;
    uint32 side, mode, val, mag, difference, x, y, z, other, relative, left, right, distance, product, row;
    uint32 *base;
    FUNCTION_MARKER(0x800430FC, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    side = (uint32)(actor - actor_identity);
    opponent = actor_select_peer(actor);
    mode = match_control.session.mode;
    if (mode == 7)
    {
        val = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
        mag = (sint32)val < 0 ? 0 - val : val;
        difference = mag - 256;
        if ((sint32)difference > 0)
            correction[2] = (sint32)val > 0 ? 0 - difference : difference;
        val = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
        mag = (sint32)val < 0 ? 0 - val : val;
        difference = mag - 5120;
        if ((sint32)difference > 0)
            correction[0] = (sint32)val > 0 ? 0 - difference : difference;
        other = (uint32)(actor - actor_identity);
        if (!other)
        {
            val = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            left = (sint32)val >= 0;
        }
        else if (other == 1)
        {
            val = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            left = (sint32)val <= 0;
        }
        else
        {
            left = 0;
        }
        if (left)
        {
            correction[0] = 0 - val;
            mag = (sint32)correction[0] < 0 ? 0 - correction[0] : correction[0];
            if ((sint32)mag >= 1001)
            {
                motion_playback_actor->properties = (0x5000);
                motion_control_actor->attack_seen[1] = (uint8)0;
                motion_control_actor->attack_seen[0] = (uint8)0;
                combat_actor->body_locked = (uint8)1;
            }
        }
        difference = (uint32)-4608 - actor_pose_root[(uint32)(actor - actor_identity)].word[6];
        if ((sint32)difference > 0)
            correction[1] = difference;
    }
    else if (mode == 8 && (sint16)game_flow.scr != 6 && round_state.phase)
    {
        z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
        difference = z - 2300;
        if ((sint32)difference > 0)
            correction[2] = 0 - difference;
        val = stage_selection.stage;
        difference = z + 2200;
        if (val == 18)
        {
            x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            other = force_court.proj_x;
            val = force_court_floor(x - other);
            z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
            difference = z - val;
        }
        if ((sint32)difference < 0)
            correction[2] = 0 - difference;
        if (!combat_actor->ai_enabled)
        {
            x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            other = force_court.proj_x;
            z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
            relative = x - other;
            left = force_court_edge(0, z);
            z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
            right = force_court_edge(1, z);
            difference = relative - left;
            if ((sint32)difference < 0)
                correction[0] = 0 - difference;
            difference = relative - right;
        }
        else
        {
            x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            other = force_court.proj_x;
            difference = x + 4200 - other;
            if ((sint32)difference < 0)
                correction[0] = 0 - difference;
            difference = x - 4200 - other;
        }
        if ((sint32)difference > 0)
            correction[0] = 0 - difference;
    }
    else
    {
        val = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
        mag = (sint32)val < 0 ? 0 - val : val;
        difference = mag - 300000;
        if ((sint32)difference > 0)
            correction[0] = (sint32)val > 0 ? 0 - difference : difference;
        val = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
        mag = (sint32)val < 0 ? 0 - val : val;
        difference = mag - 300000;
        if ((sint32)difference > 0)
            correction[2] = (sint32)val > 0 ? 0 - difference : difference;
        if (combat_actor->contact_distance >= 0x1D00)
        {
            left = actor_combat[(uint32)(opponent - actor_identity)].saved_origin_x;
            right = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            x = left - right;
            left = actor_combat[(uint32)(opponent - actor_identity)].saved_origin_z;
            right = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
            z = left - right;
            distance = geometry_gte_sq_root(x * x + z * z);
            if ((sint32)distance >= 7681)
            {
                val = (sint16)transform_actor->facing[0].axis;
                distance -= 7680;
                product = distance * actor_sin_angle16_scaled(val);
                correction[0] = ((sint32)product / 32767);
                val = (sint16)transform_actor->facing[0].axis;
                product = distance * actor_cos_angle16_scaled(val);
                correction[2] = ((sint32)product / 32767);
            }
            else if (distance >= combat_actor->contact_distance)
            {
                left = combat_actor->saved_origin_x;
                right = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
                x = combat_actor->saved_origin_z;
                z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
                correction[0] = left - right;
                correction[2] = x - z;
            }
        }
    }
    if (match_control.session.mode == 7 && (sint16)motion_playback_actor->mode < 0)
    {
        actor_correction.maximum[side] = (0);
        actor_correction.step[side] = (0);
    }
    for (row = 0; row < 3; ++row)
    {
        val = actor_correction.maximum[side];
        mag = (sint32)correction[row] < 0 ? 0 - correction[row] : correction[row];
        if ((sint32)val < (sint32)mag)
            correction[row] = (sint32)correction[row] > 0 ? val : 0 - val;
    }
    world = &actor_transform[(uint32)(actor - actor_identity)];
    x = world->pos[0];
    z = world->pos[2];
    world->pos[0] = x + correction[0];
    y = world->pos[1];
    world->pos[2] = z + correction[2];
    world->pos[1] = y + correction[1];
    base = &actor_pose_root[(uint32)(actor - actor_identity)].word[5];
    x = base[0];
    z = base[2];
    base[0] = (x + correction[0]);
    y = base[1];
    base[2] = (z + correction[2]);
    base[1] = (y + correction[1]);
    val = combat_actor->flagged;
    if (!val)
        return val;
    val = actor_combat[(uint32)(opponent - actor_identity)].flagged;
    if (!val)
        return 0x80090000;
    val = actor_correction.link_active;
    if (!val)
        return val;
    owner = opponent;
    world = &actor_transform[(uint32)(owner - actor_identity)];
    x = world->pos[0];
    z = world->pos[2];
    world->pos[0] = x + correction[0];
    y = world->pos[1];
    world->pos[2] = z + correction[2];
    val = y + correction[1];
    world->pos[1] = val;
    base = &actor_pose_root[(uint32)(owner - actor_identity)].word[5];
    x = base[0];
    z = base[2];
    base[0] = (x + correction[0]);
    y = base[1];
    base[2] = (z + correction[2]);
    val = y + correction[1];
    base[1] = val;
    return val;
}

uint32 actor_normalize_motion_character(uint32 character)
{
    sint32 val = (sint16)character;
    FUNCTION_MARKER(0x8002D1DC, "SLUS_004.02");
    return val < 21 ? (uint32)val : 20;
}

uint32 actor_choose_random_motion_character(ACTOR_IDENTITY *actor)
{
    uint32 mask, count, random, sel, ordinal, idx, result;
    FUNCTION_MARKER(0x8004F2DC, "SLUS_004.02");
    ACTOR_IDENTITY *identity_actor = actor;
    mask = game_settings.character_unlocks & 0x13FFF;
    count = game_count_set_bits(mask);
    random = random_next_effect() & 0xFFF;
    sel = count ? (uint32)((sint32)random % (sint32)count) : random;
    ordinal = 0;
    idx = 0;
    for (result = 0; result < 22; ++result)
    {
        if (mask & ((uint32)1 << result))
        {
            if (ordinal == sel)
            {
                idx = result;
                break;
            }
            ++ordinal;
        }
    }
    result = actor_random_motion_characters[idx];
    identity_actor->motion_character = (uint16)result;
    return result;
}

static uint32 actor_adjust_contact_distance(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second, uint32 val)
{
    sint32 character;
    uint32 count = 0;
    FUNCTION_MARKER(0x80043A40, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_second = second;
    const ACTOR_IDENTITY *identity_first = first;
    character = (sint16)identity_first->character;
    if (character == 11 || character == 20)
        count = 1;
    character = (sint16)identity_second->character;
    if (character == 11 || character == 20)
        ++count;
    return val - count * 40;
}

uint32 actor_update_link_state(void)
{
    uint32 cur;
    FUNCTION_MARKER(0x80042FC8, "SLUS_004.02");
    cur = round_state.flagged_actor_count;
    if ((sint32)cur < 2)
        actor_correction.link_active = (0);
    else if (actor_correction.prev_flagged_count != cur)
        actor_correction.link_active = (1);
    actor_correction.prev_flagged_count = (round_state.flagged_actor_count);
    return 0x80090000;
}

uint32 actor_update_correction_limits(void)
{
    uint32 idx;
    uint32 val;
    uint32 step;
    FUNCTION_MARKER(0x80042F40, "SLUS_004.02");
    for (idx = 0; idx < 3; ++idx)
    {
        val = actor_correction.maximum[idx];
        if ((sint32)val < 2000)
        {
            step = actor_correction.step[idx];
            actor_correction.maximum[idx] = (val + step);
            step = actor_correction.step[idx];
            actor_correction.step[idx] = (step + 2);
        }
        val = actor_correction.maximum[idx];
        if ((sint32)val >= 2001)
        {
            actor_correction.maximum[idx] = (2000);
            actor_correction.step[idx] = (2);
        }
    }
    return 0;
}

uint32 actor_apply_linked_pos(const ACTOR_IDENTITY *actor)
{
    const ACTOR_IDENTITY *opponent;
    uint32 mode;
    uint32 flag;
    uint32 val;
    FUNCTION_MARKER(0x80043018, "SLUS_004.02");
    ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    opponent = actor_select_peer(actor);
    mode = match_control.session.mode;
    if (mode - 7 >= 2)
        return 0;
    flag = combat_actor->flagged;
    if (!flag)
        return flag;
    flag = actor_combat[(uint32)(opponent - actor_identity)].flagged;
    if (!flag)
        return flag;
    if ((sint16)motion_playback_actor->mode >= 0)
        return 8;
    if (mode == 8 && (sint16)motion_playback_actor->animation_age >= 19)
    {
        if (actor_contact_distance(actor, opponent) >= 0x579)
            actor_correction.link_active = (0);
    }
    flag = actor_correction.link_active;
    if (!flag)
        return flag;
    val = actor_transform[(uint32)(opponent - actor_identity)].pos[0];
    transform_actor->pos[0] = (val);
    val = actor_transform[(uint32)(opponent - actor_identity)].pos[2];
    transform_actor->pos[2] = (val);
    return val;
}

const ACTOR_CHARACTER_RECORD *actor_get_character_rec(uint32 character, uint32 variant)
{
    uint32 idx = (character << 2) | variant;

    FUNCTION_MARKER(0x8004EFF0, "SLUS_004.02");
    return actor_lookup_character_rec(idx);
}

uint32 actor_lock_reaction(const ACTOR_IDENTITY *actor)
{
    FUNCTION_MARKER(0x8002C044, "SLUS_004.02");
    ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(actor - actor_identity)];
    combat_object->reaction_locked = (uint8)1;
    return 1;
}

static uint32 actor_update_reaction_transition(const ACTOR_IDENTITY *actor, uint32 initial_return_sequence)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    const ACTOR_IDENTITY *opponent;
    uint32 first;
    uint32 second;
    uint32 distance;
    uint32 special = 0;
    uint32 kind;
    uint32 active;
    const ACTOR_ANIMATION_RECORD *rec;
    uint32 key;
    uint32 expected;
    uint32 matched;
    sint32 character;
    sint32 height;
    FUNCTION_MARKER(0x80045248, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_ROUTING *routing_actor = &actor_routing[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(identity_actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(identity_actor - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(identity_actor - actor_identity)];
    opponent = actor_select_peer(actor);
    actor_update_facing(actor, opponent);
    first = (uint32)(identity_actor - actor_identity);
    second = (uint32)(opponent - actor_identity);

    distance = actor_contact_pair(first, second)->distance;
    character = (sint16)identity_actor->character;
    combat_actor->contact_distance = (distance);
    if (character == 11 || character == 20)
        special = 1;
    character = (sint16)actor_identity[(uint32)(opponent - actor_identity)].character;
    if (character == 11 || character == 20)
        ++special;
    active = combat_actor->contact_pending;
    combat_actor->adjusted_distance = (distance - special * 40);
    if (active)
    {
        kind = actor_motion.control[(uint32)(opponent - actor_identity)].attack_power_class;
        if (kind == 0 || (kind == 2 && !combat_actor->airborne && !(motion_playback_actor->properties & 4)))
        {
            actor_motion_select_damage_transition(actor, opponent);
            height = (sint16)motion_playback_actor->mode;
            motion_control_actor->transition_path = (uint8)1;
            if (height > 0)
                motion_control_actor->attack_power_class = (uint8)1;
        }
    }
    if (match_control.session.mode == 7)
    {
        first = (uint32)(identity_actor - actor_identity);
        second = ball_control.events.impact_side;
        if (second == first + 1)
        {
            actor_get_animation(identity_actor, transition_actor->animation_id);
            combat_actor->airborne = (uint8)1;
            combat_actor->guarded = (uint8)0;
            combat_actor->hit = (uint8)1;
            actor_update_facing(actor, &actor_identity[2]);
            actor_motion_select_damage_transition(actor, opponent);
            motion_control_actor->attack_power_class = (uint8)1;
        }
    }
    if (!actor_motion_animation_identity(&transition_actor->animation))
        actor_motion_select_script_transition(actor, opponent, initial_return_sequence);
    kind = match_control.session.options.data.defeat_policy;
    if (!actor_health[(uint32)(identity_actor - actor_identity)].cur && combat_actor->hit)
    {
        lookup_reference = actor_get_animation(identity_actor, transition_actor->animation_id);
        rec = actor_motion_animation_rec(&lookup_reference);
        key = animation_record_field(rec, action_id);
        expected = actor_motion_primary_defeat_action();
        if (!kind)
        {
            matched = (key << 16) == (expected << 16);
            if (!matched)
            {
                expected = actor_motion_alternate_defeat_action();
                matched = (sint16)key == (sint16)expected;
            }
            if (matched)
            {
                combat_actor->airborne = (uint8)1;
                combat_actor->guarded = (uint8)0;
                combat_actor->hit = (uint8)1;
                motion_playback_actor->guard_mask = (uint16)0;
                actor_motion_select_damage_transition(actor, opponent);
                motion_control_actor->attack_power_class = (uint8)1;
            }
        }
        else
        {
            matched = key == (uint32)(sint32)(sint16)expected;
            if (!matched)
            {
                key = animation_record_field(rec, action_id);
                expected = actor_motion_alternate_defeat_action();
                matched = key == (uint32)(sint32)(sint16)expected;
            }
            if (matched || (!(animation_record_field(rec, action_flags) & 4) && !animation_record_field(rec, secondary_kind)))
            {
                actor_motion_begin_pose_3430(actor, opponent);
                motion_control_actor->attack_power_class = (uint8)1;
            }
        }
    }
    if ((sint16)transition_actor->kind != 33)
        return 33;
    first = (uint32)(opponent - actor_identity);
    second = (uint32)(identity_actor - actor_identity);
    routing_actor->flagged_peer = ((uint8)first);
    actor_routing[(uint32)(opponent - actor_identity)].flagged_peer = ((uint8)second);
    actor_combat[(uint32)(opponent - actor_identity)].flagged = (uint8)1;
    combat_actor->flagged = (uint8)1;
    return 1;
}

uint32 actor_update_reaction_transitions(uint32 initial_return_sequence)
{
    const ACTOR_IDENTITY *first;
    const ACTOR_IDENTITY *second;
    uint32 flag;
    FUNCTION_MARKER(0x800451B8, "SLUS_004.02");
    if (frame_clock.i & 1)
    {
        first = &actor_identity[0];
        second = &actor_identity[1];
    }
    else
    {
        first = &actor_identity[1];
        second = &actor_identity[0];
    }
    actor_update_reaction_transition(first, initial_return_sequence);
    actor_update_reaction_transition(second, initial_return_sequence);
    if (match_control.session.mode != 8)
        return 0x800B0000;
    flag = force_script.end_active;
    if (flag)
        return flag;
    return actor_update_reaction_transition(&actor_identity[2], initial_return_sequence);
}

void actor_clone_ball_state(const ACTOR_IDENTITY *src_actor, const ACTOR_HEALTH_STATE *src_health)
{
    uint32 clone_slot = (uint32)(src_actor - actor_identity);
    actor_transform[2] = actor_transform[clone_slot];
    actor_render_state.actor[2] = actor_render_state.actor[clone_slot];
    actor_identity[2] = actor_identity[clone_slot];
    actor_routing[2] = actor_routing[clone_slot];
    actor_pose_blend[2] = actor_pose_blend[clone_slot];
    actor_pose_secondary[2] = actor_pose_secondary[clone_slot];
    actor_pose_hierarchy[2] = actor_pose_hierarchy[clone_slot];
    actor_pose_frame_cache[2] = actor_pose_frame_cache[clone_slot];
    actor_pose_clone_render(2, clone_slot);
    actor_pose_root[2] = actor_pose_root[clone_slot];
    actor_motion.control[2] = actor_motion.control[clone_slot];
    actor_motion.playback[2] = actor_motion.playback[clone_slot];
    actor_combat[2] = actor_combat[clone_slot];
    actor_sound_clone_sequence(clone_slot);
    actor_motion.transition[2] = actor_motion.transition[clone_slot];
    for (uint32 result_idx = 0; result_idx < 2; ++result_idx)
        actor_contact_state.result[2][result_idx] = actor_contact_state.result[clone_slot][result_idx];
    actor_contact_state.sel_result[2] = actor_contact_state.sel_result[clone_slot];
    for (uint32 seg_idx = 0; seg_idx < 4; ++seg_idx)
        actor_contact_state.seg[2][seg_idx] = actor_contact_state.seg[clone_slot][seg_idx];
    for (uint32 hit_idx = 0; hit_idx < 14; ++hit_idx)
        actor_contact_state.hit[2][hit_idx] = actor_contact_state.hit[clone_slot][hit_idx];
    actor_health[2] = *src_health;
    actor_contact_state.displacement[2] = actor_contact_state.displacement[clone_slot];
    actor_contact_state.motion[2] = actor_contact_state.motion[clone_slot];
    for (uint32 shape_idx = 0; shape_idx < 8; ++shape_idx)
        actor_contact_state.body[2][shape_idx] = actor_contact_state.body[clone_slot][shape_idx];
    actor_input_state.history[2] = actor_input_state.history[clone_slot];
    actor_input_state.samples[2] = actor_input_state.samples[clone_slot];
}

void actor_setup_noop(void)
{
    FUNCTION_MARKER(0x80035CE0, "SLUS_004.02");
}

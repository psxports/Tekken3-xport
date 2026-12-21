#ifndef ACTOR_H
#define ACTOR_H

#include <stddef.h>

#include "xport.h"
#include "animation_resource.h"

typedef struct ACTOR_IDENTITY ACTOR_IDENTITY;

void actor_reset_correction_state(void);
uint32 actor_update_reaction_transitions(uint32 initial_return_sequence);
uint32 actor_lock_reaction(const ACTOR_IDENTITY *actor);
uint32 actor_update_correction_limits(void);
uint32 actor_update_link_state(void);
uint32 actor_apply_linked_pos(const ACTOR_IDENTITY *actor);

typedef struct ACTOR_ROUTING
{
    uint8 ai_owner;
    uint8 opponent_slot;
    uint8 back_color_override;
    uint8 default_peer;
    uint8 flagged_peer;
    uint8 reaction_peer;
    uint8 connected_peer;
} ACTOR_ROUTING;

extern ACTOR_ROUTING actor_routing[3];

typedef struct ACTOR_COMBAT_STATE
{
    uint16 win_count;
    uint16 round_result;
    uint16 finish_pose;
    uint8 col_disabled;
    uint8 active;
    uint8 flagged;
    uint8 ai_enabled;
    uint8 input_flipped;
    uint8 force_input_orientation;
    uint8 forced_input_flip;
    uint8 force_ai_active;
    uint8 guard_enabled;
    uint16 event_damage;
    uint8 contact_pending;
    uint8 guarded;
    uint8 hit;
    uint8 attack_connected;
    uint8 attack_missed;
    uint8 counter_hit;
    uint8 range_hit;
    uint8 body_contact;
    uint8 contact_actor[3];
    uint8 body_locked;
    uint8 animation_committed;
    uint8 airborne;
    uint8 soft_landing;
    uint8 hard_landing;
    uint8 knocked_out;
    uint8 reaction_locked;
    uint8 button_latch[3];
    uint8 attack_seg_count;
    uint8 damage_event_kind;
    uint8 pose_blending;
    uint8 special_hit;
    uint8 received_special_hit;
    uint16 damage_mag;
    uint16 damage_override;
    uint16 script_damage;
    uint16 hit_freeze_frames;
    uint32 adjusted_distance;
    uint32 contact_distance;
    uint32 contact_dx;
    uint32 contact_dz;
    uint16 hit_pause_ticks;
    uint16 movement_ticks;
    uint16 movement_step;
    uint16 movement_script_ticks;
    uint16 movement_heading;
    const sint16 *movement_script;
    uint16 rotation_ticks;
    uint16 rotation_step;
    uint16 reaction_ticks;
    uint16 recovery_ticks;
    uint16 turn_lock_ticks;
    uint16 counter_window_ticks;
    uint16 push_bonus;
    uint16 push_bonus_ticks;
    uint16 command_cooldown;
    uint32 saved_origin_x;
    uint32 saved_origin_z;
    uint16 prev_motion_action;
    uint16 recovery_chain_kind;
    uint16 last_motion_frame;
    uint16 last_motion_action;
} ACTOR_COMBAT_STATE;

extern ACTOR_COMBAT_STATE actor_combat[3];

typedef struct ACTOR_HEALTH_STATE
{
    uint32 cur;
    uint32 max;
    uint32 saved;
    uint16 ratio;
} ACTOR_HEALTH_STATE;

extern ACTOR_HEALTH_STATE actor_health[3];

void actor_clone_ball_state(const ACTOR_IDENTITY *src_actor, const ACTOR_HEALTH_STATE *src_health);

uint32 actor_health_set_max(const ACTOR_IDENTITY *object);
void actor_health_clear(uint32 pad);
uint32 actor_health_save_round(const ACTOR_IDENTITY *first_actor, const ACTOR_IDENTITY *second_actor);
uint32 actor_health_update_ratio(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
uint32 actor_health_apply_damage(const ACTOR_IDENTITY *actor);

typedef struct ACTOR_IDENTITY
{
    uint16 side;
    uint16 variant_key;
    uint16 motion_character;
    uint16 character;
    uint8 sound_character;
    uint16 model;
    uint8 opponent_slot;
} ACTOR_IDENTITY;

extern ACTOR_IDENTITY actor_identity[3];

typedef union ACTOR_FACING
{
    struct
    {
        uint16 axis, heading, delta, mag, quadrant, movement_heading;
    };

    uint16 v[6];
} ACTOR_FACING;

typedef char ACTOR_FACING_ALIAS[(sizeof(ACTOR_FACING) == sizeof(uint16) * 6 && offsetof(ACTOR_FACING, axis) == 0 && offsetof(ACTOR_FACING, heading) == sizeof(uint16) && offsetof(ACTOR_FACING, delta) == sizeof(uint16) * 2 && offsetof(ACTOR_FACING, mag) == sizeof(uint16) * 3 && offsetof(ACTOR_FACING, quadrant) == sizeof(uint16) * 4 && offsetof(ACTOR_FACING, movement_heading) == sizeof(uint16) * 5) ? 1 : -1];

typedef struct ACTOR_TRANSFORM
{
    uint32 pos[3];
    uint16 angle[3];
    uint16 root_offset[3];
    ACTOR_FACING facing[2];
    uint16 turn_accumulator;
    sint16 model_scale;
    sint16 motion_scale;
} ACTOR_TRANSFORM;

extern ACTOR_TRANSFORM actor_transform[3];

uint32 actor_model_for_variant(uint16 variant_key);
uint32 actor_set_model(ACTOR_IDENTITY *actor, uint32 model_slot);
uint32 actor_set_character(ACTOR_IDENTITY *actor, uint32 character, uint32 variant);

enum
{
    ACTOR_ANIMATION_DIRECTORY_COUNT = 4023
};

ACTOR_ANIMATION_REFERENCE actor_get_animation(const ACTOR_IDENTITY *actor, sint16 key);
uint32 actor_reset_round(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 reset_pos);

uint32 actor_update_physics(const ACTOR_IDENTITY *actor);
uint32 actor_update_contact_frame(uint32 count);
uint32 actor_reset_body_contacts(void);
void actor_reset_hit_reaction(const ACTOR_IDENTITY *object);

uint32 actor_select_peer_slot(const ACTOR_IDENTITY *object);
const ACTOR_IDENTITY *actor_select_peer(const ACTOR_IDENTITY *object);

uint32 actor_update_facing(const ACTOR_IDENTITY *object, const ACTOR_IDENTITY *opponent);
uint32 actor_constrain_pos(const ACTOR_IDENTITY *actor);

uint32 actor_choose_random_motion_character(ACTOR_IDENTITY *actor);

uint32 actor_normalize_motion_character(uint32 character);

typedef struct ACTOR_CHARACTER_NAME
{
    const uint8 *native;
    uint32 encoded;
} ACTOR_CHARACTER_NAME;

typedef struct ACTOR_CHARACTER_RECORD
{
    ACTOR_CHARACTER_NAME name;
    uint8 name_tex;
    uint8 width;
    uint8 sound_character;
    uint8 motion_character;
    uint8 stage;
    uint8 music;
} ACTOR_CHARACTER_RECORD;

const ACTOR_CHARACTER_RECORD *actor_lookup_character_rec(sint32 key);
const ACTOR_CHARACTER_RECORD *actor_get_character_rec_by_key(sint32 key);
const ACTOR_CHARACTER_RECORD *actor_get_character_rec(uint32 character, uint32 variant);

void actor_setup_noop(void);

#endif

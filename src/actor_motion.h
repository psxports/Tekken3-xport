#ifndef ACTOR_MOTION_H
#define ACTOR_MOTION_H

#include <stddef.h>

#include "xport.h"
#include "animation_resource.h"
#include "actor.h"
#include "replay.h"

typedef struct ACTOR_FRAME_EVENT
{
    uint16 frame;
    uint16 command;
} ACTOR_FRAME_EVENT;

typedef char ACTOR_FRAME_EVENT_LAYOUT[(sizeof(ACTOR_FRAME_EVENT) == 4 &&
    offsetof(ACTOR_FRAME_EVENT, command) == 2) ? 1 : -1];

typedef struct ACTOR_FRAME_EVENT_INPUT
{
    const uint8 *events;
    size_t size;
} ACTOR_FRAME_EVENT_INPUT;

typedef enum ACTOR_FRAME_EVENT_FIELD
{
    ACTOR_EVENT_FRAME,
    ACTOR_EVENT_COMMAND,
    ACTOR_EVENT_ARGUMENT
} ACTOR_FRAME_EVENT_FIELD;

ACTOR_FRAME_EVENT_INPUT actor_frame_events(ACTOR_RESOURCE_INPUT input, uint32 address);
uint32 actor_frame_event_field(ACTOR_FRAME_EVENT_INPUT input, size_t event, ACTOR_FRAME_EVENT_FIELD field);

const uint8 *actor_motion_script_view(ACTOR_RESOURCE_INPUT src, uint32 size);

const uint16 *actor_motion_animation_reaction(const ACTOR_ANIMATION_RECORD *animation);
const uint16 *actor_motion_range_reaction(uint16 idx);
sint32 actor_motion_contact_limit(uint16 idx);
const uint16 *actor_motion_special_hit_reaction(void);

typedef struct ACTOR_MOTION_REQUEST
{
    uint16 key;
    uint16 dirty;
    ACTOR_MOTION_RESOURCE_SOURCE resource;
} ACTOR_MOTION_REQUEST;

ACTOR_ANIMATION_RECORD *actor_motion_animation_rec(ACTOR_ANIMATION_REFERENCE *reference);
const ACTOR_ANIMATION_RECORD *actor_motion_animation_view(const ACTOR_ANIMATION_REFERENCE *reference);
uint32 actor_motion_animation_identity(const ACTOR_ANIMATION_REFERENCE *reference);
const ACTOR_ANIMATION_RECORD *actor_motion_pose_rec(const ACTOR_IDENTITY *actor);

typedef struct ACTOR_MOTION_TRANSITION
{
    uint16 start_frame, kind;
    uint16 command_bit7, command_bit6;
    uint16 animation_id;
    ACTOR_ANIMATION_REFERENCE animation;
    const uint16 *damage_resource;
} ACTOR_MOTION_TRANSITION;

typedef struct ACTOR_MOTION_PLAYBACK
{
    ACTOR_ANIMATION_REFERENCE pose_animation;
    uint16 pose_frame;
    ACTOR_ANIMATION_REFERENCE animation;
    uint16 frame;
    uint16 prev_frame;
    uint16 animation_age;
    uint16 power;
    uint32 properties;
    uint16 attack_mask;
    uint16 guard_mask;
    uint8 damage_class;
    uint8 hit_height;
    uint16 landing_timer;
    uint16 frame_offset;
    uint16 frame_step;
    uint16 mode;
    uint16 special_pose;
    uint32 approach_dx;
    uint32 approach_dz;
    uint16 motion_ticks;
} ACTOR_MOTION_PLAYBACK;

typedef struct ACTOR_MOTION_CONTROL
{
    uint8 approach_mode;
    uint8 attack_seen[3];
    uint8 frame_reset;
    uint8 reaction_active;
    uint8 attack_registered;
    uint8 guard_retained;
    uint8 alternate_pose;
    uint8 transition_path;
    uint8 button_latch_hold;
    uint16 airborne_motion;
    uint16 launch_mode;
    uint16 velocity_active;
    uint16 vertical_mode;
    uint16 floor_height;
    uint16 horizontal_speed;
    uint16 velocity_x;
    uint16 velocity_y;
    uint16 velocity_z;
    uint16 action;
    uint16 prev_action;
    uint32 target_x;
    uint32 target_z;
    uint32 root_origin_x;
    uint32 root_origin_z;
    uint8 active_seg_count;
    uint8 sequence_history_enabled;
    uint8 pose_variant;
    uint8 attack_power_class;
    uint8 pos_change_kind;
    uint8 turn_mode;
    uint8 blend_trigger;
    uint8 hold_pose;
    uint8 effect_active;
    uint8 counter_pose;
    uint8 root_delta_pending;
    uint8 approach_target_pending;
    uint8 reserved_motion_flag;
    uint8 script_transition_pending;
} ACTOR_MOTION_CONTROL;

typedef struct ACTOR_MOTION_STATE
{
    ACTOR_MOTION_TRANSITION transition[3];
    ACTOR_MOTION_PLAYBACK playback[3];
    ACTOR_MOTION_CONTROL control[3];
    ACTOR_MOTION_RESOURCE_SOURCE banks[3];
    ACTOR_MOTION_REQUEST requests[3];
    uint32 reaction_duration[3];
} ACTOR_MOTION_STATE;

extern ACTOR_MOTION_STATE actor_motion;

uint32 actor_motion_animation_action_flags(ACTOR_ANIMATION_REFERENCE animation);

uint32 actor_motion_relocate_intro(ACTOR_MOTION_RESOURCE_SOURCE src);
uint32 actor_motion_bind_characters(void);
uint32 actor_motion_relocate_bank(sint32 bank_idx);
ACTOR_MOTION_SECTION_VIEW actor_motion_get_table(uint32 idx);

void actor_motion_invalidate(sint32 channel);
uint32 actor_motion_prepare(uint32 mode);
uint32 actor_motion_reserve_first(void);
uint32 actor_motion_load_pending(void);

uint32 actor_motion_begin_round(const ACTOR_IDENTITY *object, const ACTOR_IDENTITY *opponent);
uint32 actor_motion_begin_variant_pose(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 variant);
uint32 actor_motion_begin_pose_3436(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
uint32 actor_motion_begin_pose_3429(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
uint32 actor_motion_begin_pose(const ACTOR_IDENTITY *actor, uint32 animation);
uint32 actor_motion_begin_pose_3430(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
uint32 actor_motion_update_hit_commands(void);
uint32 actor_motion_select_script_transition(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 initial_return_sequence);
uint32 actor_motion_select_damage_transition(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
uint32 actor_motion_get_blend_span(const ACTOR_IDENTITY *object);
uint32 actor_motion_should_hold_pose(const ACTOR_IDENTITY *actor);
uint32 actor_motion_frames_until_transition(const ACTOR_IDENTITY *object);
uint32 actor_motion_frames_until_end(const ACTOR_IDENTITY *object);

uint32 actor_motion_update_pose_frame(const ACTOR_IDENTITY *object, REPLAY_ACTOR_TRACK track);
uint32 actor_motion_adjust_pose_mode(const ACTOR_IDENTITY *object);
uint32 actor_motion_should_blend_pose(const ACTOR_IDENTITY *object);

uint32 actor_motion_blend_window(const ACTOR_IDENTITY *actor);
uint32 actor_motion_is_action_six(const ACTOR_IDENTITY *object);

void actor_motion_scale_vector(uint16 *first, uint16 *second, uint16 *third, const ACTOR_IDENTITY *object);

uint32 actor_motion_reserved_storage_size(uint32 small);

uint32 actor_motion_update_frame(void);

uint32 actor_update_animation_events(const ACTOR_IDENTITY *actor);

uint32 actor_motion_primary_defeat_action(void);

uint32 actor_motion_alternate_defeat_action(void);

uint32 actor_motion_is_force_hold_action(uint32 val);

#endif

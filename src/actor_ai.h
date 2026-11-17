#ifndef ACTOR_AI_H
#define ACTOR_AI_H

#include "xport.h"
#include "actor.h"

struct ACTOR_COMMAND_ROW;
struct ACTOR_ANIMATION_RECORD;

typedef struct ACTOR_AI_CONTEXT
{
    const ACTOR_IDENTITY *actor;
    const ACTOR_IDENTITY *opponent;
} ACTOR_AI_CONTEXT;

extern ACTOR_AI_CONTEXT actor_ai_context;

typedef struct ACTOR_AI_SCHEDULER
{
    uint32 stagger_updates;
    uint32 attack_hold[2];
    uint32 input_hold[2];
} ACTOR_AI_SCHEDULER;

extern ACTOR_AI_SCHEDULER actor_ai_scheduler;

void actor_ai_init_candidate_pool(void);

typedef struct ACTOR_AI_STATE ACTOR_AI_STATE;

typedef uint32 (*ACTOR_AI_CALLBACK)(ACTOR_AI_STATE *state);

typedef struct ACTOR_AI_CALLBACKS
{
    ACTOR_AI_CALLBACK opponent;
    ACTOR_AI_CALLBACK actor;
    ACTOR_AI_CALLBACK filter;
} ACTOR_AI_CALLBACKS;

typedef struct ACTOR_AI_STATUS
{
    uint16 actor_animation_changed;
    uint16 approach_pressure;
    uint16 animation_ticks;
    uint16 heading;
    uint16 prev_frame;
    uint16 candidate_mode;
    uint16 movement_mode;
    uint16 actor_basic_posture;
    uint16 special_posture;
    uint16 posture_ticks;
    uint16 input_repeat_ticks;
    uint16 prev_animation_frame;
    uint16 actor_has_attack_window;
    uint16 actor_special_attack;
    uint32 opponent_attack_age;
    uint32 opponent_recovery_age;
    uint16 opponent_character4_special;
    uint8 next_attack_preference;
    uint8 attack_preference;
    uint8 next_pressure_preference;
    uint8 pressure_preference;
    uint8 defense_decision;
    uint8 posture_latch;
    uint8 response_decision;
    uint16 sequence_phase;
    uint16 sequence_wait;
    uint32 sequence_animation_identity;
    const struct ACTOR_COMMAND_ROW *sequence_entry;
    uint16 command_scan_complete;
    uint16 frame_scan_latch;
    uint16 frame_scan_limit;
    uint16 actor_attack_cycles;
    uint16 attack_pressure_threshold;
    uint8 opponent_character14_state;
    uint8 opponent_character19_state;
    uint16 opponent_blockable;
    uint16 opponent_attack_start_delta;
    uint16 opponent_attacking;
    uint16 opponent_attack_transition_ticks;
    uint16 opponent_special_attack;
    uint16 opponent_attack_cycles;
    uint16 opponent_vertical_offset;
    uint16 input_policy;
} ACTOR_AI_STATUS;

typedef struct ACTOR_AI_COMMAND_STATE
{
    uint16 frame_phase;
    uint16 held_input;
    uint16 prev_input;
    const uint16 *input_sequence;
    ACTOR_MOTION_SECTION_VIEW animation_table;
    const ACTOR_IDENTITY *opponent;
    uint32 last_actor_animation_identity;
    uint16 command_action_flags;
    uint8 command_secondary_kind;
    uint32 condition_flags;
    uint16 attack_cooldown;
    uint16 attack_mode;
    uint16 reaction_ticks;
    uint16 input_hold_ticks;
    uint16 candidate_count;
    uint16 eligible_count;
} ACTOR_AI_COMMAND_STATE;

uint32 actor_ai_load_default_sequence(ACTOR_AI_STATE *object);

typedef struct ACTOR_AI_TIMERS
{
    uint16 action_hold_ticks;
    uint16 movement_hold_ticks;
    uint16 movement_limit_ticks;
    uint16 damage_response_ticks;
    uint16 attack_followup_ticks;
    uint16 attack_pressure_ticks;
    uint16 command_retry_ticks;
    uint16 policy_hold_ticks;
    uint16 reaction_gate_ticks;
    uint16 parameter_boost_ticks;
} ACTOR_AI_TIMERS;

typedef struct ACTOR_AI_DECISION_MEMORY
{
    const struct ACTOR_COMMAND_ROW *command_entries[4];
    const struct ACTOR_COMMAND_ROW *attack_entries[48];
    const struct ACTOR_COMMAND_ROW *frame_entries[10];
    uint32 damage_actions[8];
    uint16 command_pending;
    uint16 command_count;
    uint16 attack_pending;
    uint16 attack_count;
    uint16 frame_pending;
    uint16 frame_count;
    uint16 history_next;
    uint16 repeated_damage;
    uint32 prev_health;
} ACTOR_AI_DECISION_MEMORY;

typedef struct ACTOR_AI_OBSERVATION
{
    uint32 own_distance_band;
    uint32 opponent_distance_band;
    uint32 actor_distance;
    uint32 decision_distance;
    uint32 distance_delta;
    uint32 actor_animation_flags;
    uint32 actor_animation_properties;
    uint32 actor_animation_kind;
    uint32 opponent_animation_flags;
    uint32 opponent_animation_properties;
    uint32 opponent_animation_kind;
} ACTOR_AI_OBSERVATION;

typedef struct ACTOR_AI_TUNING_PROFILE
{
    uint8 hold_ticks[4];
    uint16 command_delay;
    uint16 delay_variation[4];
    uint16 decision_values[48];
} ACTOR_AI_TUNING_PROFILE;

typedef struct ACTOR_AI_CHARACTER_CONFIG
{
    uint16 distance_values[6];
} ACTOR_AI_CHARACTER_CONFIG;

typedef struct ACTOR_AI_FORCE_TIMING
{
    uint16 attack_hold_ticks;
    uint16 input_hold_ticks;
    uint16 attack_threshold;
} ACTOR_AI_FORCE_TIMING;

typedef struct ACTOR_AI_TUNING
{
    ACTOR_AI_TUNING_PROFILE profiles[2];
    ACTOR_AI_CHARACTER_CONFIG characters[2];
    const ACTOR_AI_FORCE_TIMING *force_timing;
} ACTOR_AI_TUNING;

struct ACTOR_AI_STATE
{
    uint16 owner;
    ACTOR_AI_CALLBACKS callbacks;
    ACTOR_AI_TUNING tuning;
    ACTOR_AI_OBSERVATION observation;
    ACTOR_AI_TIMERS timers;
    ACTOR_AI_DECISION_MEMORY memory;
    ACTOR_AI_COMMAND_STATE commands;
    ACTOR_AI_STATUS status;
};

extern ACTOR_AI_STATE actor_ai_states[2];

uint32 actor_ai_character4_opponent_policy(ACTOR_AI_STATE *state);
uint32 actor_ai_character14_opponent_policy(ACTOR_AI_STATE *state);
uint32 actor_ai_character3_policy(ACTOR_AI_STATE *state);
uint32 actor_ai_character0_opponent_policy(ACTOR_AI_STATE *object);
uint32 actor_ai_character10_opponent_policy(ACTOR_AI_STATE *state);
uint32 actor_ai_character13_opponent_policy(ACTOR_AI_STATE *state);
uint32 actor_ai_character16_opponent_policy(ACTOR_AI_STATE *state);
uint32 actor_ai_character19_opponent_policy(ACTOR_AI_STATE *state);
uint32 actor_ai_character4_policy(ACTOR_AI_STATE *state);
uint32 actor_ai_character6_policy(ACTOR_AI_STATE *object);

uint32 actor_ai_reset_actor(const ACTOR_IDENTITY *object, uint32 first, uint32 second, uint32 third);
uint32 actor_ai_assign_pads(void);
uint32 actor_ai_update_input(const ACTOR_IDENTITY *actor_ref, uint16 *held_output, uint16 *pressed_output);

#endif

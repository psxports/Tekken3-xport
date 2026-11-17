#ifndef ROUND_H
#define ROUND_H

#include "xport.h"
#include "actor.h"

typedef struct ROUND_SNAPSHOT
{
    uint32 number;
    sint32 wins[2];
} ROUND_SNAPSHOT;

typedef struct ROUND_PAUSE_STATE
{
    uint32 resume_request;
    uint32 owner;
    uint32 prev_owner;
    uint32 sim_owner;
    uint32 training_entry;
    uint8 menu_cursor;
    uint8 menu_action;
    uint8 menu_cooldown;
} ROUND_PAUSE_STATE;

typedef struct ROUND_STATE
{
    uint32 phase;
    uint32 phase_ticks;
    uint32 reset_request;
    uint32 phase_timeout;
    uint32 phase_ready;
    uint32 time_left;
    uint32 timer_disabled;
    uint32 sim_tick;
    uint32 prev_sim_tick;
    uint32 presentation_phase;
    uint32 animation_done[2];
    ROUND_PAUSE_STATE pause;
    uint32 replay_state;
    uint32 replay_step;
    uint32 number;
    uint32 skip_requested;
    uint32 result_skip_gate;
    uint32 replay_start_recorded;
    uint32 flagged_actor_count;
    uint32 simulation_hold;
    uint32 finish_result;
    uint32 training_pause_result;
    uint32 training_hit_override[3];
    uint32 character15_button_variant[2];
    uint16 result_flags;
    uint16 wins_required;
    uint16 round_cap;
} ROUND_STATE;

extern ROUND_STATE round_state;

uint32 round_update(void);
uint32 round_begin(void);
uint32 round_is_active(void);
uint32 round_apply_reset(void);

uint32 round_update_pause(void);

uint32 round_count_flagged_actors(void);

uint32 round_save_snapshot(ROUND_SNAPSHOT *output);
uint32 round_restore_snapshot(const ROUND_SNAPSHOT *src);

uint32 round_allows_sequence_sound(void);

uint32 round_play_announcer(void);

uint32 round_play_character_cue(const ACTOR_IDENTITY *actor);

uint32 round_play_result_cue(void);

uint32 round_play_winner_cue(void);

uint32 round_update_pause_scr(uint32 paused);

uint32 round_is_finish_presentation(void);

uint32 round_is_active_presentation(void);

#endif

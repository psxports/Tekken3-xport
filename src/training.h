#ifndef TRAINING_H
#define TRAINING_H

#include "xport.h"
#include "actor.h"

enum
{
    TRAINING_RESOURCE_RANK = 6
};

typedef struct TRAINING_STATS
{
    uint32 total_damage;
    uint32 combo_damage;
    uint32 shown_damage;
    uint16 base_damage;
    uint16 hit_damage;
    uint16 show_ticks;
    uint16 damage_frames;
    uint8 hits;
    uint8 added_hits;
    uint8 ended_hits;
    uint8 prev_hits;
    uint8 replay_prev_hits;
    uint8 replay_ended_hits;
    uint8 hit_flag_d3;
    uint8 hit_flag_d4;
    uint8 prev_peer_state;
    uint8 shown_hits;
    uint8 chain;
    uint8 prev_chain;
} TRAINING_STATS;

typedef struct TRAINING_HIT_MESSAGE
{
    uint16 action;
    uint16 ticks;
    uint16 x;
    uint16 y;
} TRAINING_HIT_MESSAGE;

typedef struct TRAINING_HIT_MESSAGES
{
    uint8 head;
    TRAINING_HIT_MESSAGE entries[4];
} TRAINING_HIT_MESSAGES;

typedef struct TRAINING_INPUT
{
    uint16 held;
    uint16 pressed;
    uint16 repeated;
    uint16 mapped_held;
    uint16 mapped_pressed;
    uint16 actor_pressed;
    uint16 actor_prev_held;
} TRAINING_INPUT;

typedef struct TRAINING_CONTROL
{
    uint16 elapsed;
    uint16 replay_idle_ticks;
    uint8 mode_menu_active;
    uint8 entry_pause_ticks;
    uint8 menu_mode;
    uint8 selection[3];
    uint8 playback_actor;
    uint8 playback_sequence;
    uint8 opponent_behavior;
    uint8 opponent_move_category;
    uint8 opponent_move_variant;
    uint8 opponent_control;
    uint8 auto_replay_mode;
    uint8 playback_state;
    uint8 status_enabled;
    uint8 primary_actor;
    uint8 secondary_actor;
    uint8 pose_flag;
    uint8 playback_enabled;
    uint8 actor_status[2];
    uint8 paused;
    uint8 prev_paused;
    uint8 colors[17];
    uint8 stats_enabled;
    uint8 force_hit_enabled;
    uint8 key_config_active;
    uint8 command_history_enabled;
    uint8 playback_buttons;
    uint8 playback_input_mode;
    uint8 command_ui_state;
    uint8 command_ui_ticks;
    uint8 command_flags[2];
    uint8 default_settings;
    uint8 rec_trigger;
    uint8 menu_delay;
    uint8 actor_busy[2];
    uint8 menu_exit_flag;
} TRAINING_CONTROL;

typedef struct TRAINING_SEQUENCE
{
    const uint32 *commands;
    const uint16 *actions;
    uint16 command_count;
    uint16 action_count;
} TRAINING_SEQUENCE;

typedef struct TRAINING_SEQUENCE_SET
{
    const TRAINING_SEQUENCE *sequences;
    uint32 count;
} TRAINING_SEQUENCE_SET;

extern const TRAINING_SEQUENCE_SET training_sequence_sets[20];

typedef struct TRAINING_RECORDING_IO
{
    uint32 idle_ticks[2];
    uint16 held[2];
} TRAINING_RECORDING_IO;

extern TRAINING_STATS training_stats[2];
extern TRAINING_HIT_MESSAGES training_hit_messages;
extern TRAINING_INPUT training_input;
extern TRAINING_CONTROL training_control;
extern TRAINING_RECORDING_IO training_recording_io;

void training_restore_shared_presentation(void);
uint32 training_init(void);

uint32 training_update(void);

uint32 training_get_pose_flag(void);

uint32 training_set_held(const ACTOR_IDENTITY *actor, uint32 held);

uint32 training_draw_selection_shading(uint32 *ordering, uint32 packet);

#endif

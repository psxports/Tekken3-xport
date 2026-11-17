#ifndef MATCH_H
#define MATCH_H

#include <stddef.h>

#include "xport.h"
#include "actor.h"

typedef struct MATCH_COSTUME_CHOICE
{
    uint32 character;
    uint32 costume;
    uint32 enabled;
    uint32 priority;
} MATCH_COSTUME_CHOICE;

typedef struct MATCH_COSTUME_INPUT
{
    MATCH_COSTUME_CHOICE *choice[2];
} MATCH_COSTUME_INPUT;

typedef union MATCH_SELECTION_OPTIONS
{
    uint32 word;
    struct
    {
        uint8 skip;
        uint8 change_character;
        uint8 quick_select;
        uint8 modifier;
    } data;
} MATCH_SELECTION_OPTIONS;

typedef union MATCH_OPTIONS
{
    uint32 word[3];
    uint8 byte[12];
    struct
    {
        uint8 pause_enabled;
        uint8 join_enabled;
        uint8 reset_selection_on_join;
        uint8 round_hud_variant;
        uint8 draw_winner_policy;
        uint8 restore_health;
        uint8 early_result_policy;
        uint8 defeat_policy;
        MATCH_SELECTION_OPTIONS selection;
    } data;
} MATCH_OPTIONS;

typedef union MATCH_PROGRESS
{
    uint32 word[5];
    struct
    {
        uint32 battle_idx;
        uint32 match_count;
        uint32 round_ticks;
        uint32 carry_ticks;
        uint32 total_ticks;
    } data;
} MATCH_PROGRESS;

typedef union MATCH_RESULT_WORD
{
    uint32 word;
    uint16 half[2];
    uint8 byte[4];
} MATCH_RESULT_WORD;

typedef struct MATCH_TEAM
{
    uint8 fighter[8];
    uint8 cur_slot;
    uint8 next_slot;
    uint8 sel_count;
    uint8 costume;
    uint8 total;
} MATCH_TEAM;

typedef struct MATCH_LADDER_ENTRY
{
    uint8 character;
    uint8 costume;
    uint8 difficulty;
    uint8 reserved;
} MATCH_LADDER_ENTRY;

typedef struct MATCH_STAGE_RESULT
{
    uint32 ticks;
    uint8 character;
    uint8 costume;
    uint16 side;
} MATCH_STAGE_RESULT;

/* Mode changes retain shared bytes and partial writes */
typedef union MATCH_MODE_STORAGE
{
    uint32 word[34];
    struct
    {
        MATCH_RESULT_WORD player[2];
        MATCH_RESULT_WORD totals;
        MATCH_RESULT_WORD stage_key;
        MATCH_RESULT_WORD opponent;
        MATCH_RESULT_WORD recent_idx;
        uint32 recent_character[4];
        uint16 defeat_count[22];
    } result;
    struct
    {
        uint16 history[16];
        uint8 history_count;
        MATCH_TEAM team[2];
        uint8 reserved;
        uint16 frequency[22];
    } team;
    struct
    {
        uint8 prefix[88];
        MATCH_LADDER_ENTRY roster[10];
        uint32 reserved;
        uint32 final_round_latch;
    } arcade;
    struct
    {
        uint8 prefix[12];
        uint16 frequency[22];
        uint32 last_character;
    } ball;
    struct
    {
        uint32 score;
        MATCH_RESULT_WORD selection;
        uint8 flags;
        uint8 sel[4];
    } force;
    struct
    {
        uint32 prefix[2];
        MATCH_STAGE_RESULT row[10];
    } stage_result;
} MATCH_MODE_STORAGE;

typedef struct MATCH_SESSION
{
    uint32 mode;
    MATCH_OPTIONS options;
    uint8 entry_reserved;
    uint8 preserve_roster;
    uint8 selection_transition;
    uint8 challenger_active;
    uint8 selection_layout;
    uint8 selection_phase;
    uint8 selection_variant;
    uint8 selection_flags;
    uint8 selection_status;
    uint8 selection_detail;
    uint8 stage;
    uint8 music;
    uint8 human_count;
    uint8 human_mask;
    uint8 human_side;
    uint8 cpu_side;
    uint8 round_limit;
    uint8 result;
    uint8 winner;
    uint8 loser;
    MATCH_PROGRESS progress;
    MATCH_MODE_STORAGE variant;
} MATCH_SESSION;

typedef char MATCH_OPTIONS_LAYOUT[(sizeof(MATCH_OPTIONS) == 12 && offsetof(MATCH_OPTIONS, data.selection) == 8) ? 1 : -1];
typedef char MATCH_PROGRESS_LAYOUT[(sizeof(MATCH_PROGRESS) == 20) ? 1 : -1];
typedef char MATCH_RESULT_WORD_LAYOUT[(sizeof(MATCH_RESULT_WORD) == 4) ? 1 : -1];
typedef char MATCH_TEAM_LAYOUT[(sizeof(MATCH_TEAM) == 13 && offsetof(MATCH_TEAM, total) == 12) ? 1 : -1];
typedef char MATCH_LADDER_LAYOUT[(sizeof(MATCH_LADDER_ENTRY) == 4) ? 1 : -1];
typedef char MATCH_STAGE_RESULT_LAYOUT[(sizeof(MATCH_STAGE_RESULT) == 8 && offsetof(MATCH_STAGE_RESULT, side) == 6) ? 1 : -1];
typedef char MATCH_VARIANT_LAYOUT[(sizeof(MATCH_MODE_STORAGE) == 136) ? 1 : -1];
typedef char MATCH_RESULT_ALIAS[(offsetof(MATCH_MODE_STORAGE, result.defeat_count) == 40) ? 1 : -1];
typedef char MATCH_TEAM_ALIAS[(offsetof(MATCH_MODE_STORAGE, team.team) == 33 && offsetof(MATCH_MODE_STORAGE, team.frequency) == 60) ? 1 : -1];
typedef char MATCH_ARCADE_ALIAS[(offsetof(MATCH_MODE_STORAGE, arcade.roster) == 88 && offsetof(MATCH_MODE_STORAGE, arcade.final_round_latch) == 132) ? 1 : -1];
typedef char MATCH_BALL_ALIAS[(offsetof(MATCH_MODE_STORAGE, ball.frequency) == 12 && offsetof(MATCH_MODE_STORAGE, ball.last_character) == 56) ? 1 : -1];
typedef char MATCH_FORCE_ALIAS[(offsetof(MATCH_MODE_STORAGE, force.sel) == 9) ? 1 : -1];
typedef char MATCH_STAGE_ALIAS[(offsetof(MATCH_MODE_STORAGE, stage_result.row) == 8) ? 1 : -1];
typedef char MATCH_SESSION_LAYOUT[(sizeof(MATCH_SESSION) == 192 && offsetof(MATCH_SESSION, progress) == 36 && offsetof(MATCH_SESSION, variant) == 56) ? 1 : -1];

typedef struct MATCH_CONTROL_STATE
{
    uint32 roster_pool_count;
    uint16 ai_enabled[2];
    uint16 human_enabled[2];
    uint16 selection_retained[2];
    uint16 sel_character[2];
    uint16 sel_costume[2];
    uint16 input_mask;
    uint8 primary_player;
    uint8 secondary_player;
    uint16 win_streak;
    uint16 difficulty;
    uint8 ai_level;
    uint16 hud_enabled;
    uint16 join_locked;
    uint32 damage_disabled;
    uint16 demo_active;
    uint16 round_time_setting;
    uint16 guard_damage;
    MATCH_SESSION session;
} MATCH_CONTROL_STATE;

extern MATCH_CONTROL_STATE match_control;

uint32 match_update(void);
uint32 match_select_primary(uint32 side);
uint32 match_rec_win(uint32 side);

void match_resolve_round(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);

extern const uint8 match_demo_roster[14];

uint32 match_selection_status(uint32 player);
uint32 match_accept_challenger(uint32 idx);
uint32 match_reconcile_costumes(uint32 pad);

uint32 match_pressed_buttons(void);

uint32 match_arcade_prompt_kind(MATCH_SESSION *context, uint32 actor_idx);
uint32 match_team_prompt_kind(MATCH_SESSION *context, uint32 actor_idx);
uint32 match_time_attack_prompt_kind(MATCH_SESSION *context, uint32 actor_idx);
uint32 match_survival_prompt_kind(MATCH_SESSION *context, uint32 actor_idx);
uint32 match_arcade_latch_final_round(void);

uint32 match_update_selection_modifier(uint32 pad);

uint32 match_reset_result_totals(void);

#endif

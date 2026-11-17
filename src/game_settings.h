#ifndef GAME_SETTINGS_H
#define GAME_SETTINGS_H

#include <stddef.h>

#include "xport.h"

typedef struct GAME_SETTINGS
{
    uint32 character_unlocks;
    uint32 costume_unlocks;
    uint32 ending_unlocks;
    uint32 feature_flags;
    uint32 frame_count;
    uint8 speaker_output;
    uint8 bgm_selection;
    uint8 difficulty;
    uint8 fight_count;
    uint8 round_time;
    uint8 guard_damage;
    uint8 continue_character_change;
    uint8 alternate_menu_style;
    uint8 rumble[2];
    uint8 cursor[2];
    uint8 quick_select;
    uint8 auto_save;
    uint8 last_score_character;
    uint8 demo_roster_cursor;
    uint32 force_rec;
    uint8 force_completions;
    uint8 cursor_hold;
    uint8 unlock_rotation;
    uint8 unlock_accelerated;
    uint16 unlock_counter;
    uint8 unlock_initialized;
    uint8 intro_limit;
    uint8 intro_selection;
    uint8 reserved[3];
    uint8 scr_x;
    uint8 scr_y;
    uint8 ball_unlocked;
    uint8 ending_gallery_unlocked;
    uint8 bindings[2][8];
} GAME_SETTINGS;

extern GAME_SETTINGS game_settings;
extern const GAME_SETTINGS game_settings_defaults;

typedef char GAME_SETTINGS_RECORD_SIZE[(sizeof(GAME_SETTINGS) == 72) ? 1 : -1];
typedef char GAME_SETTINGS_CHARACTER_UNLOCKS_OFFSET[(offsetof(GAME_SETTINGS, character_unlocks) == 0) ? 1 : -1];
typedef char GAME_SETTINGS_COSTUME_UNLOCKS_OFFSET[(offsetof(GAME_SETTINGS, costume_unlocks) == 4) ? 1 : -1];
typedef char GAME_SETTINGS_ENDING_UNLOCKS_OFFSET[(offsetof(GAME_SETTINGS, ending_unlocks) == 8) ? 1 : -1];
typedef char GAME_SETTINGS_FEATURE_FLAGS_OFFSET[(offsetof(GAME_SETTINGS, feature_flags) == 12) ? 1 : -1];
typedef char GAME_SETTINGS_FRAME_COUNT_OFFSET[(offsetof(GAME_SETTINGS, frame_count) == 16) ? 1 : -1];
typedef char GAME_SETTINGS_SPEAKER_OUTPUT_OFFSET[(offsetof(GAME_SETTINGS, speaker_output) == 20) ? 1 : -1];
typedef char GAME_SETTINGS_BGM_SELECTION_OFFSET[(offsetof(GAME_SETTINGS, bgm_selection) == 21) ? 1 : -1];
typedef char GAME_SETTINGS_DIFFICULTY_OFFSET[(offsetof(GAME_SETTINGS, difficulty) == 22) ? 1 : -1];
typedef char GAME_SETTINGS_FIGHT_COUNT_OFFSET[(offsetof(GAME_SETTINGS, fight_count) == 23) ? 1 : -1];
typedef char GAME_SETTINGS_ROUND_TIME_OFFSET[(offsetof(GAME_SETTINGS, round_time) == 24) ? 1 : -1];
typedef char GAME_SETTINGS_GUARD_DAMAGE_OFFSET[(offsetof(GAME_SETTINGS, guard_damage) == 25) ? 1 : -1];
typedef char GAME_SETTINGS_CONTINUE_CHARACTER_CHANGE_OFFSET[(offsetof(GAME_SETTINGS, continue_character_change) == 26) ? 1 : -1];
typedef char GAME_SETTINGS_ALTERNATE_MENU_STYLE_OFFSET[(offsetof(GAME_SETTINGS, alternate_menu_style) == 27) ? 1 : -1];
typedef char GAME_SETTINGS_RUMBLE_OFFSET[(offsetof(GAME_SETTINGS, rumble) == 28) ? 1 : -1];
typedef char GAME_SETTINGS_CURSOR_OFFSET[(offsetof(GAME_SETTINGS, cursor) == 30) ? 1 : -1];
typedef char GAME_SETTINGS_QUICK_SELECT_OFFSET[(offsetof(GAME_SETTINGS, quick_select) == 32) ? 1 : -1];
typedef char GAME_SETTINGS_AUTO_SAVE_OFFSET[(offsetof(GAME_SETTINGS, auto_save) == 33) ? 1 : -1];
typedef char GAME_SETTINGS_LAST_SCORE_CHARACTER_OFFSET[(offsetof(GAME_SETTINGS, last_score_character) == 34) ? 1 : -1];
typedef char GAME_SETTINGS_DEMO_ROSTER_CURSOR_OFFSET[(offsetof(GAME_SETTINGS, demo_roster_cursor) == 35) ? 1 : -1];
typedef char GAME_SETTINGS_FORCE_RECORD_OFFSET[(offsetof(GAME_SETTINGS, force_rec) == 36) ? 1 : -1];
typedef char GAME_SETTINGS_FORCE_COMPLETIONS_OFFSET[(offsetof(GAME_SETTINGS, force_completions) == 40) ? 1 : -1];
typedef char GAME_SETTINGS_CURSOR_HOLD_OFFSET[(offsetof(GAME_SETTINGS, cursor_hold) == 41) ? 1 : -1];
typedef char GAME_SETTINGS_UNLOCK_ROTATION_OFFSET[(offsetof(GAME_SETTINGS, unlock_rotation) == 42) ? 1 : -1];
typedef char GAME_SETTINGS_UNLOCK_ACCELERATED_OFFSET[(offsetof(GAME_SETTINGS, unlock_accelerated) == 43) ? 1 : -1];
typedef char GAME_SETTINGS_UNLOCK_COUNTER_OFFSET[(offsetof(GAME_SETTINGS, unlock_counter) == 44) ? 1 : -1];
typedef char GAME_SETTINGS_UNLOCK_INITIALIZED_OFFSET[(offsetof(GAME_SETTINGS, unlock_initialized) == 46) ? 1 : -1];
typedef char GAME_SETTINGS_INTRO_LIMIT_OFFSET[(offsetof(GAME_SETTINGS, intro_limit) == 47) ? 1 : -1];
typedef char GAME_SETTINGS_INTRO_SELECTION_OFFSET[(offsetof(GAME_SETTINGS, intro_selection) == 48) ? 1 : -1];
typedef char GAME_SETTINGS_RESERVED_OFFSET[(offsetof(GAME_SETTINGS, reserved) == 49) ? 1 : -1];
typedef char GAME_SETTINGS_SCREEN_X_OFFSET[(offsetof(GAME_SETTINGS, scr_x) == 52) ? 1 : -1];
typedef char GAME_SETTINGS_SCREEN_Y_OFFSET[(offsetof(GAME_SETTINGS, scr_y) == 53) ? 1 : -1];
typedef char GAME_SETTINGS_BALL_UNLOCKED_OFFSET[(offsetof(GAME_SETTINGS, ball_unlocked) == 54) ? 1 : -1];
typedef char GAME_SETTINGS_ENDING_GALLERY_UNLOCKED_OFFSET[(offsetof(GAME_SETTINGS, ending_gallery_unlocked) == 55) ? 1 : -1];
typedef char GAME_SETTINGS_BINDINGS_OFFSET[(offsetof(GAME_SETTINGS, bindings) == 56) ? 1 : -1];

uint32 game_settings_unlock_character(uint32 kind);

uint32 game_settings_refresh_unlocks(void);

#endif

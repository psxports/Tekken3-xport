#ifndef ACTOR_INPUT_H
#define ACTOR_INPUT_H

#include <stddef.h>

#include "xport.h"
#include "actor.h"

typedef struct ACTOR_COMMAND_ROW
{
    uint16 input;
    uint8 character_filter;
    uint8 predicate;
    uint16 argument;
    uint16 animation_key;
    uint8 action;
    uint8 first_frame;
    uint8 last_frame;
    uint8 expansion_count;
} ACTOR_COMMAND_ROW;

typedef char ACTOR_COMMAND_ROW_LAYOUT[
    sizeof(ACTOR_COMMAND_ROW) == 12 &&
    offsetof(ACTOR_COMMAND_ROW, argument) == 4 &&
    offsetof(ACTOR_COMMAND_ROW, animation_key) == 6 &&
    offsetof(ACTOR_COMMAND_ROW, action) == 8 ? 1 : -1];

typedef enum ACTOR_INPUT_SLOT
{
    ACTOR_INPUT_FIRST,
    ACTOR_INPUT_SECOND,
    ACTOR_INPUT_THIRD,
    ACTOR_INPUT_SLOT_COUNT
} ACTOR_INPUT_SLOT;

typedef struct ACTOR_PAD_REPEAT
{
    uint32 dir;
    uint32 ticks;
} ACTOR_PAD_REPEAT;

typedef struct ACTOR_INPUT_HISTORY
{
    uint32 count;
    uint32 cursor;
    uint32 merge_ticks;
    uint8 entries[10];
} ACTOR_INPUT_HISTORY;

typedef struct ACTOR_INPUT_SAMPLES
{
    uint32 cursor;
    uint8 frames[60];
    uint16 edges[60];
    uint16 dir_mask;
    uint16 pressed_buttons;
    uint16 held_buttons;
    uint16 scripted_input;
    uint32 button_counts[4];
} ACTOR_INPUT_SAMPLES;

typedef struct ACTOR_INPUT_STATE
{
    uint32 mode[ACTOR_INPUT_SLOT_COUNT];
    uint32 command_classification[ACTOR_INPUT_SLOT_COUNT];
    uint32 scripted_held[ACTOR_INPUT_SLOT_COUNT];
    uint16 latched_sample[ACTOR_INPUT_SLOT_COUNT];
    ACTOR_PAD_REPEAT repeat[2];
    ACTOR_INPUT_HISTORY history[ACTOR_INPUT_SLOT_COUNT];
    ACTOR_INPUT_SAMPLES samples[ACTOR_INPUT_SLOT_COUNT];
} ACTOR_INPUT_STATE;

extern ACTOR_INPUT_STATE actor_input_state;
extern const uint16 *const actor_input_short_patterns[63];
extern const uint16 *const actor_input_long_patterns[41];

uint32 actor_update_input(const ACTOR_IDENTITY *actor);
uint32 actor_set_input_mode(uint32 side, uint32 val);
uint32 actor_set_all_input_modes(uint32 val);
uint32 actor_update_input_mode(const ACTOR_IDENTITY *actor);

uint32 actor_clear_input(const ACTOR_IDENTITY *object);

uint32 actor_update_button_latches(const ACTOR_IDENTITY *actor);
uint32 actor_update_scripted_held(const ACTOR_IDENTITY *actor);
uint32 actor_update_input_orientation(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second);

uint32 actor_input_enable_sequence_history(const ACTOR_IDENTITY *object);
uint32 actor_input_disable_sequence_history(const ACTOR_IDENTITY *object);
uint32 actor_input_advance_sequence_history(const ACTOR_IDENTITY *object);

const ACTOR_COMMAND_ROW *actor_input_command_row(ACTOR_ANIMATION_REFERENCE command_src, uint32 address);
uint16 actor_input_command_opcode(ACTOR_ANIMATION_REFERENCE command_src, uint32 address);
uint32 actor_input_test_command(const ACTOR_COMMAND_ROW *row, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);

uint32 actor_input_match_character(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 type);
const ACTOR_COMMAND_ROW *actor_input_select_script_command(ACTOR_ANIMATION_REFERENCE command_src, uint32 sequence, uint32 frame, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 initial_return_sequence);

const ACTOR_COMMAND_ROW *actor_input_select_hit_command(ACTOR_ANIMATION_REFERENCE command_src, uint32 sequence, uint32 frame, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 initial_return_sequence);

#endif

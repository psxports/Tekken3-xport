#include <string.h>

#include "training_commands.h"
#include "game_functions.h"

typedef struct TRAINING_COMMAND_STATE
{
    uint32 words[50];
    uint32 playback_pos;
    uint32 playback_word;
    uint32 action_pos;
    uint16 actions[50];
    uint32 rec_pos[2];
} TRAINING_COMMAND_STATE;

static TRAINING_COMMAND_STATE training_commands;

static uint32 training_clear_action_history(void)
{
    uint16 *entry = training_commands.actions;
    uint32 idx;

    FUNCTION_MARKER(0x800B7CB0, "SLUS_004.02-BNS-logical-01");
    for (idx = 0; idx < 50; ++idx)
    {
        *entry = 0;
        ++entry;
    }
    return 0x800B8D48;
}

uint32 training_clear_recorded_commands(uint32 idx)
{
    uint32 row;
    uint32 *cursor;

    FUNCTION_MARKER(0x800B744C, "SLUS_004.02-BNS-logical-01");
    cursor = training_commands.words;
    for (row = 0; row < 50; ++row)
    {
        *cursor = (*cursor & 0xFFFFFF00) | (((uint32)0 & 0xFF));
        *cursor = (*cursor & 0xFFFF00FF) | (((uint32)0 & 0xFF) << 8);
        *cursor = (*cursor & 0x8000FFFF);
        ++cursor;
    }
    training_commands.rec_pos[idx] = (0);
    training_recording_io.idle_ticks[idx] = 30;
    return 30;
}

void training_rewind_command_playback(uint32 idx)
{
    uint32 val;

    FUNCTION_MARKER(0x800B7C24, "SLUS_004.02-BNS-logical-01");
    if ((sint32)training_commands.rec_pos[idx] < 0)
    {
        val = training_commands.playback_word;
        training_commands.playback_pos = (0);
        training_commands.playback_word = (val & 0x8000FFFF);
        training_commands.playback_word &= 0xFFFFFF00;
        training_commands.playback_word &= 0xFFFF00FF;
    }
    else
    {
        val = training_commands.words[0];
        training_commands.playback_pos = (0);
        training_commands.playback_word = (val);
    }
    training_commands.action_pos = (0);
    training_clear_action_history();
}

sint32 training_load_command_sequence(uint32 idx, uint32 sequence)
{
    uint32 row, val;
    const TRAINING_SEQUENCE_SET *table;
    const TRAINING_SEQUENCE *desc;
    const uint32 *src;
    uint32 *dst;
    sint32 character, count;

    FUNCTION_MARKER(0x800B7994, "SLUS_004.02-BNS-logical-01");
    character = (sint16)actor_identity[idx].motion_character;
    table = &training_sequence_sets[(uint32)character];
    if (!table->count)
        return 0;
    desc = table->sequences + sequence;
    src = desc->commands;
    count = (sint16)desc->command_count;
    if (!count)
    {
        dst = training_commands.words;
        for (row = 0; row < 50; ++row)
        {
            *dst = (*dst & 0xFFFFFF00) | (((uint32)0 & 0xFF));
            *dst = (*dst & 0xFFFF00FF) | (((uint32)0 & 0xFF) << 8);
            val = *dst;
            *dst = (val & 0x8000FFFF);
            ++dst;
        }
        training_commands.rec_pos[idx] = (0);
        training_recording_io.idle_ticks[idx] = 30;
        return 0;
    }
    training_commands.rec_pos[idx] = ((uint32)(count - 1));
    dst = training_commands.words;
    for (row = 0; (sint32)row < count; ++row)
    {
        val = *src;
        ++src;
        *dst = val;
        ++dst;
    }
    return count;
}

uint32 training_recorded_command_pos(uint32 idx)
{
    FUNCTION_MARKER(0x800B7908, "SLUS_004.02-BNS-logical-01");
    return training_commands.rec_pos[idx];
}

void training_rec_command_input(uint32 idx)
{
    uint32 pos, input, packed, word, flags;
    uint32 *entry;
    sint32 count;

    FUNCTION_MARKER(0x800B74CC, "SLUS_004.02-BNS-logical-01");
    pos = training_commands.rec_pos[idx];
    input = training_recording_io.held[idx] & 0xF0F0;
    entry = training_commands.words + pos;
    packed = (((*entry & 0xFF) << 4) | (((*entry >> 8) & 0xFF) << 12)) & 0xFFFF;
    if (packed != input)
    {
        ++pos;
        if ((sint32)pos < 0)
            pos = 49;
        else if ((sint32)pos >= 50)
            pos = 0;
        entry = training_commands.words + pos;
        *entry = (*entry & 0xFFFFFF00) | ((((input >> 4) & 15) & 0xFF));
        *entry = (*entry & 0xFFFF00FF) | (((input >> 12) & 0xFF) << 8);
        word = (*entry & 0x8000FFFF) | 0x10000;
        *entry = word;
        flags = actor_combat[idx].input_flipped != 0;
        word = (word & 0x7FFFFFFF) | (flags << 31);
        *entry = word;
        training_commands.rec_pos[idx] = (pos);
        return;
    }
    word = *entry;
    count = (sint32)(word << 1) >> 17;
    packed = (word & 0x8000FFFF) | (((uint32)(count + 1) & 0x7FFF) << 16);
    *entry = packed;
    count = (sint32)(packed << 1) >> 17;
    if (count >= 0x3FFF)
        *entry = ((packed & 0x8000FFFF) | 0x3FFF0000);
}

void training_finish_command_recording(uint32 idx)
{
    uint32 pos, val;
    uint32 *slot;
    uint32 *entry;

    FUNCTION_MARKER(0x800B7CD4, "SLUS_004.02-BNS-logical-01");
    slot = &training_commands.rec_pos[idx];
    pos = *slot;
    entry = training_commands.words + pos;
    val = (*entry & 0x8000FFFF) | 0x10000;
    *entry = val;
    if ((sint32)*slot < 0)
    {
        val = training_commands.playback_word;
        training_commands.playback_pos = (0);
        training_commands.playback_word = (val & 0x8000FFFF);
        training_commands.playback_word &= 0xFFFFFF00;
        training_commands.playback_word &= 0xFFFF00FF;
    }
    else
    {
        val = training_commands.words[0];
        training_commands.playback_pos = (0);
        training_commands.playback_word = (val);
    }
    training_commands.action_pos = (0);
    training_clear_action_history();
}

uint32 training_apply_command_playback(uint32 idx)
{
    ACTOR_INPUT_SAMPLES *samples;
    uint32 word, packed, next, limit, val, dir, input;
    sint32 count;

    FUNCTION_MARKER(0x800B7D84, "SLUS_004.02-BNS-logical-01");
    samples = &actor_input_state.samples[idx];
    for (;;)
    {
        word = training_commands.playback_word;
        count = ((sint32)(word << 1) >> 17) - 1;
        packed = (word & 0x8000FFFF) | (((uint32)count & 0x7FFF) << 16);
        training_commands.playback_word = (packed);
        if (!((uint32)count & 0x4000))
            break;
        next = training_commands.playback_pos + 1;
        training_commands.playback_pos = (next);
        limit = training_commands.rec_pos[idx];
        if ((sint32)limit < (sint32)next || (sint32)next >= 50)
        {
            if ((sint32)limit < 0)
            {
                val = training_commands.playback_word;
                training_commands.playback_pos = (0);
                training_commands.playback_word = (val & 0x8000FFFF);
                training_commands.playback_word &= 0xFFFFFF00;
                training_commands.playback_word &= 0xFFFF00FF;
            }
            else
            {
                val = training_commands.words[0];
                training_commands.playback_pos = (0);
                training_commands.playback_word = (val);
            }
            return 0;
        }
        val = training_commands.words[next];
        training_commands.playback_pos = (next);
        training_commands.playback_word = (val);
    }
    dir = ((training_commands.playback_word >> 8) & 0xFF);
    if ((sint32)packed < 0)
    {
        if (dir & 8)
            dir = (dir & 0xFFF7) | 2;
        else if (dir & 2)
            dir = (dir & 0xFFFD) | 8;
    }
    input = ((training_commands.playback_word & 0xFF) << 4) | (dir << 12);
    samples->scripted_input = (uint16)input;
    actor_input_state.mode[idx] = (2);
    return 1;
}

void training_capture_action_history(uint32 idx)
{
    uint32 frame, cursor, action, next;
    ACTOR_ANIMATION_REFERENCE animation;

    FUNCTION_MARKER(0x800B7EF0, "SLUS_004.02-BNS-logical-01");
    animation = actor_motion.playback[idx].animation;
    frame = (animation_record_field(actor_motion_animation_view(&animation), attack_first_frame));
    if (!frame || (sint16)actor_motion.playback[idx].frame != (sint32)frame)
        return;
    cursor = training_commands.action_pos;
    action = actor_motion.control[idx].action;
    next = cursor + 1;
    training_commands.actions[cursor] = (uint16)action;
    if ((sint32)next >= 50)
        next = 0;
    training_commands.action_pos = (next);
}

uint32 training_load_action_sequence(uint32 side, uint32 selection)
{
    const TRAINING_SEQUENCE_SET *table = &training_sequence_sets[(uint32)(sint16)actor_identity[side].motion_character];
    const TRAINING_SEQUENCE *rec;
    const uint16 *src;
    uint32 *cursor;
    uint32 idx;
    sint32 count;

    FUNCTION_MARKER(0x800B7F80, "SLUS_004.02-BNS-logical-01");
    if (!table->count)
        return 0;
    rec = table->sequences + selection;
    src = rec->actions;
    count = (sint16)rec->action_count;
    if (!count)
    {
        cursor = training_commands.words;
        for (idx = 0; idx < 50; ++idx)
        {
            uint32 val;
            *cursor = (*cursor & 0xFFFFFF00) | (((uint32)0 & 0xFF));
            *cursor = (*cursor & 0xFFFF00FF) | (((uint32)0 & 0xFF) << 8);
            val = *cursor;
            *cursor = (val & 0x8000FFFF);
            ++cursor;
        }
        training_commands.rec_pos[side] = (0);
        training_recording_io.idle_ticks[side] = 30;
        return 0;
    }
    training_commands.action_pos = ((uint32)count);
    for (idx = 0; (sint32)idx < count; ++idx)
    {
        uint32 val = *src;
        ++src;
        training_commands.actions[idx] = (uint16)val;
    }
    return count;
}

uint32 training_get_sequence_count(TRAINING_CONTROL *control)
{
    const TRAINING_SEQUENCE_SET *table;
    sint32 idx, character;

    FUNCTION_MARKER(0x800B7AE8, "SLUS_004.02-BNS-logical-01");
    idx = (sint8)control->playback_actor;
    character = (sint16)actor_identity[((uint32)idx)].motion_character;
    table = &training_sequence_sets[(uint32)character];
    return table->count;
}

void training_draw_command_history(TRAINING_CONTROL *control)
{
    uint16 history[100][2];
    uint32 pos, state, played, dir_before, buttons_before, dir_after, buttons_after;
    uint32 dir, buttons, prev_dir, prev_buttons, count, recent, row, shown, start, x;
    uint32 *entry;

    FUNCTION_MARKER(0x800B7648, "SLUS_004.02-BNS-logical-01");
    pos = training_commands.rec_pos[(uint32)(sint8)control->playback_actor];
    state = control->command_ui_state;
    played = training_commands.playback_pos;
    dir_before = 0;
    buttons_before = 1;
    dir_after = 0;
    buttons_after = 1;
    if (state == 2 || (state == 3 && (control->command_ui_ticks & 0x10)))
    {
        dir_before = 3;
        buttons_before = 0;
        dir_after = 3;
        buttons_after = 0;
    }
    else if (state == 4 || state == 5)
    {
        dir_after = 3;
        buttons_after = 0;
    }
    ++pos;
    if ((sint32)pos < 0)
        pos = 49;
    else if ((sint32)pos >= 50)
        pos = 0;
    prev_dir = 0;
    prev_buttons = 0;
    count = 0;
    recent = 0;
    for (row = 0; row < 50; ++row)
    {
        entry = training_commands.words + pos;
        if (!pos)
            recent = 0;
        dir = ((*entry >> 8) & 0xFF);
        if (dir && dir != prev_dir)
        {
            history[count][0] = (((*entry >> 8) & 0xFF) << 12);
            history[count][1] = ((sint32)played < (sint32)pos ? dir_after : dir_before);
            ++count;
            ++recent;
        }
        buttons = (*entry & 0xFF);
        if (buttons & (buttons ^ prev_buttons))
        {
            history[count][0] = ((*entry & 0xFF) << 4);
            history[count][1] = ((sint32)played < (sint32)pos ? buttons_after : buttons_before);
            ++count;
            ++recent;
        }
        ++pos;
        prev_dir = ((*entry >> 8) & 0xFF);
        prev_buttons = (*entry & 0xFF);
        if ((sint32)pos < 0)
            pos = 49;
        else if ((sint32)pos >= 50)
            pos = 0;
    }
    if (control->playback_input_mode)
    {
        shown = recent < 16 ? recent : 15;
        if (count < shown)
            shown = count;
    }
    else
    {
        shown = count < 16 ? count : 15;
    }
    if (!control->playback_enabled)
        return;
    if (!(sint8)control->menu_mode || !shown)
        return;
    start = count - shown;
    x = 12;
    for (row = 0; row < shown; ++row)
    {
        buttons = history[start][0];
        state = history[start][1];
        ++start;
        if (buttons & 0xF000)
        {
            training_draw_dir_icon(x, 400, buttons, state);
            x += 23;
        }
        else if (buttons & 0xF0)
        {
            training_draw_button_icon(x, 400, buttons, state);
            x += 23;
        }
    }
}

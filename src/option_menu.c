#include <stdlib.h>
#include <string.h>

#include "render_scratch.h"
#include "option_menu.h"
#include "game_functions.h"
#include "frontend_assets.h"
#include "psx_gpu.h"

static uint32 option_menu_input(OPTION_MENU_PAGE *state);
static uint32 option_menu_draw(OPTION_MENU_PAGE *state);
static uint32 option_menu_adjust_scr(OPTION_MENU_PAGE *state);
static uint32 option_menu_draw_mode_badges(uint32 mask);

static const uint8 option_disp_adjust_format[] = "%c%f%H%VDISPLAY ADJUST\n";
static const uint8 option_disp_default_format[] = "%f%H%V%cDEFAULT%c: PUSH START";
static const uint8 option_disp_exit_format[] = "%f%H%V%c   EXIT%c: PUSH       OR";

typedef struct OPTION_MODE_BADGE
{
    uint32 mode;
    uint32 tex;
} OPTION_MODE_BADGE;

typedef struct OPTION_MENU_STATE
{
    OPTION_MENU_PAGE pages[6];
    uint8 cur_page;
    OPTION_MODE_BADGE mode_badges[8];
    uint32 mode_badge_count;
} OPTION_MENU_STATE;

static const OPTION_MODE_BADGE option_mode_badge_templates[8] = {
    {0, 2119499776},
    {1, 2119306752},
    {2, 2119638016},
    {3, 2119576064},
    {4, 2119251968},
    {7, 2119452160},
    {8, 2119717888},
    {5, 2119197184},
};

static const uint8 option_text_hard[5] = "HARD";

static const uint8 option_text_medium[7] = "MEDIUM";

static const uint8 option_text_easy[5] = "EASY";

static const uint8 option_text_5[2] = {53, 0};

static const uint8 option_text_4[2] = {52, 0};

static const uint8 option_text_3[2] = {51, 0};

static const uint8 option_text_2[2] = {50, 0};

static const uint8 option_text_1[2] = {49, 0};

static const uint8 option_text_abc[6] = "  abc";

static const uint8 option_text_60sec[6] = "60SEC";

static const uint8 option_text_50sec[6] = "50SEC";

static const uint8 option_text_40sec[6] = "40SEC";

static const uint8 option_text_30sec[6] = "30SEC";

static const uint8 option_text_20sec[6] = "20SEC";

static const uint8 option_text_stereo[7] = "STEREO";

static const uint8 option_text_mono[5] = "MONO";

static const uint8 option_text_yes[4] = "YES";

static const uint8 option_text_no[3] = {78, 79, 0};

static const uint8 option_text_silent[7] = "SILENT";

static const uint8 option_text_arcade[7] = "ARCADE";

static const uint8 option_text_remixed[8] = "REMIXED";

static const uint8 option_text_exit[5] = "EXIT";

static const uint8 option_text_memory_card[] = "SAVE DATA";

static const uint8 option_text_disp_adjust[15] = "DISPLAY ADJUST";

static const uint8 option_text_recs[8] = "RECORDS";

static const uint8 option_text_key_cfg[18] = "KEY CONFIGURATION";

static const uint8 option_text_game_option[12] = "GAME OPTION";

static const uint8 option_text_speaker_out[12] = "SPEAKER OUT";

static const uint8 option_text_bgm_select[11] = "BGM SELECT";

static const uint8 option_text_quick_select[13] = "QUICK SELECT";

static const uint8 option_text_select_cursor_hold[19] = "SELECT CURSOR HOLD";

static const uint8 option_text_guard_damage[13] = "GUARD DAMAGE";

static const uint8 option_text_character_change_at_continue[29] = "CHARACTER CHANGE AT CONTINUE";

static const uint8 option_text_round_time[11] = "ROUND TIME";

static const uint8 option_text_fight_count[12] = "FIGHT COUNT";

static const uint8 option_text_difficulty_level[17] = "DIFFICULTY LEVEL";

static const uint8 option_text_auto_save[10] = "AUTO SAVE";

static const uint8 option_text_card_load[] = "LOAD";

static const uint8 option_text_card_save[] = "SAVE";

static const uint8 option_text_key_config[11] = "KEY CONFIG";

static const uint8 option_text_option_mode[12] = "OPTION MODE";

static const uint8 option_text_1d[4] = "%1d";

static const uint8 option_text_2d[4] = "%2d";

static const uint8 *const option_difficulty_values[3] = {option_text_easy, option_text_medium, option_text_hard};

static const uint8 *const option_fight_count_values[5] = {option_text_1, option_text_2, option_text_3, option_text_4, option_text_5};

static const uint8 *const option_round_time_values[6] = {option_text_20sec, option_text_30sec, option_text_40sec, option_text_50sec, option_text_60sec, option_text_abc};

static const uint8 *const option_speaker_values[2] = {option_text_mono, option_text_stereo};

static const uint8 *const option_boolean_values[2] = {option_text_no, option_text_yes};

static const uint8 *const option_music_values[3] = {option_text_remixed, option_text_arcade, option_text_silent};

static OPTION_MENU_STATE option_menu_state;
static const OPTION_MENU_ENTRY root_entries[6] = {
    {&option_menu_state.cur_page, option_text_game_option, NULL, 0, 0, 1, 1, 1, 0},
    {&option_menu_state.cur_page, option_text_key_cfg,     NULL, 0, 0, 2, 4, 1, 0},
    {&option_menu_state.cur_page, option_text_recs,        NULL, 0, 0, 1, 2, 1, 0},
    {&option_menu_state.cur_page, option_text_disp_adjust, NULL, 0, 0, 1, 5, 1, 0},
    {&option_menu_state.cur_page, option_text_memory_card, NULL, 0, 0, 1, 3, 1, 0},
    {&option_menu_state.cur_page, option_text_exit,        NULL, 0, 0, 1, 6, 1, 0},
};
static const OPTION_MENU_ENTRY setting_entries[10] = {
    {&game_settings.difficulty,                option_text_difficulty_level,             option_difficulty_values,  1, 3, 0, 1, 2, 389},
    {&game_settings.fight_count,               option_text_fight_count,                  option_fight_count_values, 1, 5, 0, 1, 2, 131},
    {&game_settings.round_time,                option_text_round_time,                   option_round_time_values,  1, 6, 0, 2, 2, 7  },
    {&game_settings.continue_character_change, option_text_character_change_at_continue, option_boolean_values,     1, 2, 0, 0, 2, 1  },
    {&game_settings.guard_damage,              option_text_guard_damage,                 option_boolean_values,     1, 2, 0, 0, 2, 7  },
    {&game_settings.cursor_hold,               option_text_select_cursor_hold,           option_boolean_values,     1, 2, 0, 0, 2, 443},
    {&game_settings.quick_select,              option_text_quick_select,                 option_boolean_values,     1, 2, 0, 0, 2, 313},
    {&game_settings.bgm_selection,             option_text_bgm_select,                   option_music_values,       1, 3, 0, 0, 2, 447},
    {&game_settings.speaker_output,            option_text_speaker_out,                  option_speaker_values,     1, 2, 0, 1, 2, 447},
    {&option_menu_state.cur_page,              option_text_exit,                         NULL,                      0, 0, 1, 0, 1, 0  },
};
static const OPTION_MENU_ENTRY card_entries[4] = {
    {&option_menu_state.cur_page, option_text_card_save, NULL,                  0, 0, 3, 0, 1, 0},
    {&option_menu_state.cur_page, option_text_card_load, NULL,                  0, 0, 3, 0, 1, 0},
    {&game_settings.auto_save,    option_text_auto_save, option_boolean_values, 2, 2, 0, 0, 2, 0},
    {&option_menu_state.cur_page, option_text_exit,      NULL,                  0, 0, 1, 0, 1, 0},
};

static const OPTION_MENU_STATE option_menu_defaults = {
    {
     {0, 0, 113, 40, 20, 100, 40, 324, root_entries, option_text_option_mode, 6, &option_menu_state.cur_page, 1, 6},
     {0, 0, 48, 40, 20, 170, 27, 324, setting_entries, option_text_game_option, 10, &option_menu_state.cur_page, 1, 0},
     {0, 0, 130, 40, 20, 100, 40, 324, NULL, NULL, 0, &option_menu_state.cur_page, 1, 0},
     {0, 0, 113, 40, 20, 100, 40, 117, card_entries, option_text_memory_card, 4, &option_menu_state.cur_page, 1, 0},
     {0, 0, 130, 40, 20, 100, 40, 324, NULL, option_text_key_config, 1, &option_menu_state.cur_page, 0, 0},
     {0, 0, 130, 40, 20, 100, 40, 117, NULL, option_text_disp_adjust, 1, &option_menu_state.cur_page, 1, 0},
     },
    223
};

static uint32 option_menu_card(OPTION_MENU_PAGE *state)
{
    uint32 phase;
    uint32 result;
    const OPTION_MODE_BADGE *src;
    OPTION_MODE_BADGE *dst;
    uint32 idx;
    uint32 count;
    uint32 first;
    uint32 second;

    FUNCTION_MARKER(0x800DD8B4, "SLUS_004.02-BNS-logical-05");
    phase = state->phase;
    switch (phase)
    {
        case 0:
            option_menu_input(state);
            break;
        case 1:
            result = game_save_store();
            sound_play_effect(0, result ? 0x546C : 0x4D87, 0);
            state->phase = 0;
            break;
        case 2:
            result = game_save_load();
            sound_play_effect(0, result ? 0x546C : 0x4D87, 0);
            state->phase = 0;
            break;
        case 3:
            game_settings.auto_save = 1;
            result = game_save_store();
            if (result)
                game_settings.auto_save = 0;
            sound_play_effect(0, result ? 0x546C : 0x4D87, 0);
            state->phase = 0;
            break;
        default:
            break;
    }
    frontend_apply_disp_settings();
    src = option_mode_badge_templates;
    dst = option_menu_state.mode_badges;
    count = 0;
    for (idx = 0; idx < 8; ++idx)
    {
        first = src->mode;
        second = src->tex;
        dst->mode = (first);
        dst->tex = (second);
        if (src->mode != 7 || game_settings.ball_unlocked != 0)
        {
            ++count;
            ++dst;
        }
        ++src;
    }
    option_menu_state.mode_badge_count = (count);
    result = option_menu_draw(state);
    game_save_draw_notice();
    return result;
}

static uint32 option_menu_input(OPTION_MENU_PAGE *state)
{
    uint32 buttons;
    uint32 other_buttons;
    uint32 selection;
    uint32 limit;
    uint32 vertical;
    uint32 horizontal;
    uint32 candidate;
    const OPTION_MENU_ENTRY *table;
    const OPTION_MENU_ENTRY *entry;
    uint32 kind;
    uint8 *output;
    uint32 val;
    uint32 sel;
    uint32 result;

    FUNCTION_MARKER(0x800DC804, "SLUS_004.02-BNS-logical-05");
    buttons = pad_input.repeated[0];
    other_buttons = pad_input.repeated[1];
    selection = state->sel;
    limit = state->count;
    buttons |= other_buttons;
    vertical = ((buttons >> 14) & 1) - ((buttons >> 12) & 1);
    horizontal = ((buttons >> 13) & 1) - (buttons >> 15);
    candidate = selection + vertical;
    if (candidate >= limit)
        candidate = limit - (selection + 1);
    if (vertical != 0)
        sound_play_effect(0, 0x546C, 0);
    sel = candidate;
    table = state->entries;
    state->sel = (sel);
    entry = table + sel;
    kind = entry->horizontal_kind;
    if (kind == 1 || kind == 2)
    {
        output = entry->output;
        val = (*output);
        limit = entry->val_count;
        candidate = val + horizontal;
        if (candidate >= limit)
            candidate = limit - (val + 1);
        if (horizontal != 0)
            sound_play_effect(0, 0x546C, 0);
        if (kind == 2 && horizontal != 0 && (candidate & 0xFF) != 0)
        {
            state->phase = (3);
        }
        else
        {
            table = state->entries;
            output = table[sel].output;
            *output = candidate;
        }
    }
    selection = state->sel;
    table = state->entries;
    entry = table + selection;
    kind = entry->action_kind;
    if (kind == 1 || kind == 2)
    {
        buttons = pad_input.pressed[0];
        other_buttons = pad_input.pressed[1];
        result = (buttons | other_buttons) & 0x8F0;
        if (result != 0)
        {
            output = entry->output;
            val = entry->action_val;
            *output = val;
            result = sound_play_effect(0, 0x4CEB, 0);
        }
        if (kind == 2)
        {
            buttons = pad_input.held[0];
            other_buttons = pad_input.held[1];
            result = buttons | other_buttons;
            if (result == 0x103)
            {
                buttons = pad_input.pressed[0];
                other_buttons = pad_input.pressed[1];
                result = buttons | other_buttons;
                if (result == 0x100)
                {
                    result = (game_settings.alternate_menu_style + 1) & 1;
                    game_settings.alternate_menu_style = (uint8)result;
                }
            }
        }
    }
    else if (kind == 3)
    {
        buttons = pad_input.pressed[0];
        other_buttons = pad_input.pressed[1];
        result = selection + 1;
        if (((buttons | other_buttons) & 0x8F0) != 0)
        {
            state->phase = (result);
            result = sound_play_effect(0, 0x546C, 0);
        }
    }
    else
    {
        result = kind < 2 ? 2 : 0x800B0000;
    }
    kind = state->exit_kind;
    if (kind != 0)
    {
        result = 1;
        if (kind == 1)
        {
            buttons = pad_input.pressed[0];
            other_buttons = pad_input.pressed[1];
            result = (buttons | other_buttons) & 0x100;
            if (result != 0)
            {
                output = state->exit_output;
                val = state->exit_val;
                *output = val;
                result = sound_play_effect(0, 0x4CEB, 0);
            }
        }
    }
    return result;
}

static uint32 option_menu_draw(OPTION_MENU_PAGE *state)
{
    uint8 *tail;
    uint8 *text_buffer = render_workspace.text_buffer;
    const uint8 *text;
    uint32 color;
    uint32 x;
    uint32 y;
    uint32 count;
    uint32 idx;
    uint32 offset;
    const OPTION_MENU_ENTRY *table;
    const uint8 *const *val_table;
    uint32 selection;
    const OPTION_MENU_ENTRY *entry;
    uint8 *output;
    uint32 val;
    uint32 label_color;
    uint32 val_color;
    uint32 width;
    uint32 timer;
    uint32 *ordering_entry;
    uint32 packet;
    uint32 kind;
    uint32 spacing;

    FUNCTION_MARKER(0x800DC474, "SLUS_004.02-BNS-logical-05");
    tail = text_copy_to_buffer(text_buffer, text_format_prefix);
    text = state->title;
    if (text != 0)
    {
        text_copy_to_buffer(tail, text);
        color = game_settings.alternate_menu_style != 0 ? 1 : 6;
        y = state->title_y;
        x = state->title_x;
        text_render_native(text_buffer, color, 1, x, y);
    }
    y = state->y;
    count = state->count;
    x = state->x;
    if ((sint32)count <= 0)
        return x - 3;
    idx = 0;
    offset = 0;
    do
    {
        table = state->entries;
        selection = state->sel;
        entry = table + offset;
        output = entry->output;
        val = (*output);
        label_color = 10;
        if (idx == selection)
        {
            kind = entry->render_kind;
            label_color = 5;
            if (kind == 1)
            {
                text = entry->label;
                width = (uint32)strlen((const char *)text) * 9;
            }
            else
            {
                width = state->val_width;
            }
            timer = frame_clock.sampled_tick;
            ordering_entry = graphics_ui_ordering_entry(0);
            packet = work_memory.packet_cursor;
            color = graphics_triangle_wave(timer << 4);
            color = graphics_scale_rgb(0xFF4020, (color >> 1) + 128);
            packet = graphics_append_native_three_word_packet(ordering_entry + 4, packet, color | 0x60000000, ((x - 3) & 0xFFFF) | ((y - 3) << 16), ((width + 6) & 0xFFFF) | 0x160000);
            work_memory.packet_cursor = packet;
        }
        entry = state->entries + offset;
        val_color = 6;
        if (entry->horizontal_kind != 0)
        {
            output = entry->output;
            color = entry->action_val;
            if (color == (*output))
                val_color = 1;
        }
        tail = text_copy_to_buffer(text_buffer, text_format_prefix);
        entry = state->entries + offset;
        text = entry->label;
        text_copy_to_buffer(tail, text);
        entry = state->entries + offset;
        kind = entry->render_kind;
        switch (kind)
        {
            case 1:
                text_render_native(text_buffer, label_color, 0, x, y);
                break;
            case 2:
                text_render_native(text_buffer, label_color, 0, x, y);
                entry = state->entries + offset;
                val_table = entry->values;
                text = val_table[val];
                text_copy_to_buffer(tail, text);
                width = (uint32)strlen((const char *)tail) * 9;
                selection = state->val_width;
                text_render_native(text_buffer, val_color, 0, x + selection - width, y, val);
                break;
            case 3:
                text_render_native(text_buffer, label_color, 0, x, y);
                text_copy_to_buffer(tail, option_text_1d);
                selection = state->val_width;
                text_render_native(text_buffer, val_color, 0, x + selection - 9, y, val);
                break;
            case 4:
                text_render_native(text_buffer, label_color, 0, x, y);
                text_copy_to_buffer(tail, option_text_2d);
                selection = state->val_width;
                text_render_native(text_buffer, val_color, 0, x + selection - 18, y, val);
                break;
            default:
                break;
        }
        ++offset;
        ++idx;
        spacing = state->row_spacing;
        count = state->count;
        y += spacing;
    } while ((sint32)idx < (sint32)count);
    return 0;
}

uint32 option_menu_update(void)
{
    uint32 initial_page;
    uint32 page;
    OPTION_MENU_PAGE *state;
    uint32 check_exit;
    uint32 saved_mode;
    uint32 exit_result;
    uint32 buffer;
    uint32 saved_packet;
    const UI_PACKET_BANK *saved_bank;
    UI_PACKET_BANK packet_bank;
    const OPTION_MODE_BADGE *src;
    OPTION_MODE_BADGE *dst;
    uint32 count;
    uint32 idx;
    uint32 first;
    uint32 second;
    const OPTION_MENU_ENTRY *entry;
    uint8 *output;
    uint32 val;
    sint32 phase;

    FUNCTION_MARKER(0x800DDE64, "SLUS_004.02-BNS-logical-05");
    initial_page = option_menu_state.cur_page;
    check_exit = 1;
    if (initial_page == 3)
    {
        page = option_menu_state.cur_page;
        val = option_menu_state.pages[page].phase;
        if (val != 0 && val != initial_page)
            check_exit = 0;
    }
    if (check_exit != 0)
    {
        saved_mode = match_control.session.mode;
        match_control.session.mode = (0);
        exit_result = game_flow_poll_frontend_reset();
        match_control.session.mode = (saved_mode);
        if (exit_result != 0)
            return 1;
    }
    buffer = frame_clock.draw_bank;
    saved_packet = work_memory.packet_cursor;
    saved_bank = work_memory.ui_packet_bank;
    if (!gpu_register_packet_range(frontend_menu_packets, sizeof(frontend_menu_packets)))
        abort();
    packet_bank.words = frontend_menu_packets[buffer];
    packet_bank.size = sizeof(frontend_menu_packets[buffer]);
    work_memory.ui_packet_bank = &packet_bank;
    work_memory.packet_cursor = 0;
    phase = (sint16)game_flow.phase;
    if (phase == 0)
    {
        frontend_menu.select_options = 1;
        frame_clock_adjust_draw_hold(1);
        tim_load_archive(frontend_options_texs.data, frontend_options_texs.bytes, NULL);
        frame_clock_adjust_draw_hold(0);
        src = option_mode_badge_templates;
        dst = option_menu_state.mode_badges;
        count = 0;
        for (idx = 0; idx < 8; ++idx)
        {
            first = src->mode;
            second = src->tex;
            dst->mode = (first);
            dst->tex = (second);
            if (src->mode != 7 || game_settings.ball_unlocked != 0)
            {
                ++count;
                ++dst;
            }
            ++src;
        }
        option_menu_state.mode_badge_count = (count);
        key_config_initialize();
        state = option_menu_state.pages;
        for (idx = 0; idx < 6; ++idx)
        {
            state->sel = (0);
            state->phase = (0);
            ++state;
        }
        option_menu_state.cur_page = (uint8)0;
        game_flow.phase = (uint16)1;
    }
    if (phase == 0 || phase == 1)
    {
        page = option_menu_state.cur_page;
        state = &option_menu_state.pages[page];
        switch (page)
        {
            case 0:
                option_menu_input(state);
                option_menu_draw(state);
                break;
            case 1:
                option_menu_input(state);
                idx = state->sel;
                entry = state->entries;
                val = entry[idx].help_id;
                option_menu_draw_mode_badges(val);
                option_menu_draw(state);
                break;
            case 2:
                if (state->phase == 0)
                {
                    score_rank_init();
                    state->phase = (state->phase + 1);
                }
                if (score_rank_update() != 0)
                {
                    output = state->exit_output;
                    val = state->exit_val;
                    state->phase = (0);
                    *output = val;
                }
                break;
            case 3:
                option_menu_card(state);
                break;
            case 4:
                if (key_config_update() != 0)
                    option_menu_state.cur_page = (uint8)0;
                break;
            case 5:
                option_menu_adjust_scr(state);
                break;
            default:
                game_flow.phase = (uint16)2;
                break;
        }
    }
    else if (phase == 2)
    {
        game_flow_start_frontend(4);
    }
    frontend_draw_background(6);
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = saved_packet;
    return 0;
}

static uint32 option_menu_adjust_scr(OPTION_MENU_PAGE *state)
{
    uint32 buttons;
    uint32 other_buttons;
    uint32 pressed;
    uint32 other_pressed;
    sint32 old_x;
    sint32 old_y;
    sint32 x;
    sint32 y;
    sint32 scaled_x;
    uint32 color;
    uint32 twice_y;
    uint32 *ordering_entry;
    uint32 packet;
    sint32 left;
    sint32 top;
    uint32 width;
    uint32 height;
    uint32 center_x;
    uint32 center_y;
    uint32 line_x;
    uint32 line_y;
    uint32 right_x;
    uint32 bottom_y;

    FUNCTION_MARKER(0x800DDA30, "SLUS_004.02-BNS-logical-05");
    frontend_apply_disp_settings();
    buttons = pad_input.repeated[0];
    other_buttons = pad_input.repeated[1];
    pressed = pad_input.pressed[0];
    other_pressed = pad_input.pressed[1];
    buttons |= other_buttons;
    if (((pressed | other_pressed) & 0x1F0) != 0)
    {
        option_menu_state.cur_page = (uint8)0;
        sound_play_effect(0, 0x4CEB, 0);
    }
    old_x = (sint8)game_settings.scr_x;
    old_y = (sint8)game_settings.scr_y;
    x = old_x + (sint32)(((buttons >> 13) & 1) - (buttons >> 15));
    y = old_y + (sint32)(((buttons >> 14) & 1) - ((buttons >> 12) & 1));
    if (x < -6)
        x = -6;
    if (x >= 15)
        x = 14;
    if (y < 0)
        y = 0;
    if (y >= 9)
        y = 8;
    pressed = pad_input.pressed[0];
    other_pressed = pad_input.pressed[1];
    if ((pressed | other_pressed) == 0x800)
    {
        x = -2;
        y = 0;
        sound_play_effect(0, 0x4D87, 0);
    }
    else if (old_x != x || old_y != y)
    {
        sound_play_effect(0, 0x546C, 0);
    }
    game_settings.scr_x = (uint8)((uint32)x);
    game_settings.scr_y = (uint8)((uint32)y);
    if (x < 0)
        scaled_x = -((-x * 91) >> 6);
    else
        scaled_x = (x * 91 + 63) >> 6;
    color = game_settings.alternate_menu_style != 0 ? 1 : 6;
    twice_y = (uint32)old_y << 1;
    text_render_native(option_disp_adjust_format, color, 1, 91 - (uint32)scaled_x, 40 - twice_y);
    text_render_native(option_disp_default_format, 0, 34 - (uint32)scaled_x, 378 - twice_y, 2, 6);
    text_render_native(option_disp_exit_format, 0, 34 - (uint32)scaled_x, 414 - twice_y, 5, 6);
    frontend_draw_face_button_icons(159 - (uint32)scaled_x, 412 - twice_y);
    ordering_entry = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    left = render_viewport.x;
    height = ((uint16)render_viewport.h);
    top = render_viewport.y;
    width = ((uint16)render_viewport.w);
    center_y = (top + (((sint16)height) >> 1));
    line_y = (center_y - 80) << 16;
    center_x = (left + (((sint16)width) >> 1));
    line_x = (center_x - 46) & 0xFFFF;
    right_x = (uint32)((sint32)(sint16)width + left - 8) & 0xFFFF;
    bottom_y = ((sint32)(sint16)height + top - 13);
    packet = graphics_append_native_three_word_packet(ordering_entry, packet, 0x60E0E0E0, (((uint32)left + 6) & 0xFFFF) | line_y, 0x00A00002);
    ordering_entry = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_three_word_packet(ordering_entry, packet, 0x60E0E0E0, line_x | (((uint32)top + 10) << 16), 0x0003005C);
    ordering_entry = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_three_word_packet(ordering_entry, packet, 0x60E0E0E0, right_x | line_y, 0x00A00002);
    ordering_entry = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_three_word_packet(ordering_entry, packet, 0x60E0E0E0, line_x | (bottom_y << 16), 0x0003005C);
    ordering_entry = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_three_word_packet(ordering_entry, packet, 0x60E0E0E0, ((center_x - 1) & 0xFFFF) | line_y, 0x00A00002);
    ordering_entry = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_three_word_packet(ordering_entry, packet, 0x60E0E0E0, line_x | ((center_y - 1) << 16), 0x0003005C);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 option_menu_draw_mode_badges(uint32 mask)
{
    uint32 cursor;
    uint32 *ordering;
    uint32 count;
    const OPTION_MODE_BADGE *entry = option_menu_state.mode_badges;
    uint32 idx = 0;
    uint32 y = 42;
    uint32 bit;
    uint32 tex;
    uint32 size;

    FUNCTION_MARKER(0x800DC2F8, "SLUS_004.02-BNS-logical-05");
    cursor = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    count = option_menu_state.mode_badge_count;
    ordering += 7;
    if (count)
    {
        do
        {
            bit = entry->mode;
            tex = entry->tex;
            if (((mask >> (bit & 31)) & 1) == 0)
                tex = (tex & 0xFFFF) | 0x7E5E0000;
            cursor = graphics_append_native_four_word_packet(ordering, cursor, 0x64808080, (y << 16) | 247, 0x000E0060, tex);
            y += 14;
            ++idx;
            count = option_menu_state.mode_badge_count;
            ++entry;
        } while (idx < count);
    }
    count = option_menu_state.mode_badge_count;
    size = (((count << 3) - count) << 17) | 96;
    cursor = graphics_append_native_three_word_packet(ordering, cursor, 0x60000000, 0x002A00F7, size);
    count = option_menu_state.mode_badge_count;
    size = (((((count << 3) - count) << 1) + 4) << 16) | 98;
    cursor = graphics_append_native_three_word_packet(ordering, cursor, 0x60C0C0C0, 0x002800F6, size);
    cursor = graphics_append_native_draw_mode(ordering, cursor, 11);
    work_memory.packet_cursor = cursor;
    return cursor;
}

void option_menu_reset_state(void)
{
    option_menu_state = option_menu_defaults;
}

#include <stdlib.h>

#include "game_functions.h"
#include "hd.h"
#include "frontend_assets.h"
#include "boot_assets.h"
#include "psx_gpu.h"

static uint32 frontend_match_resource_file(uint32 mode);

typedef struct FRONTEND_ATTRACT_STATE
{
    uint32 movie_selection;
    uint32 movie_result;
    uint32 draw_mode;
} FRONTEND_ATTRACT_STATE;

static FRONTEND_ATTRACT_STATE frontend_attract = {0, 124, 0};

uint32 frontend_configure_match(uint32 mode, uint32 pad)
{
    MATCH_SESSION *state = &match_control.session;
    uint32 idx;
    uint32 option_a;
    uint32 option_b;
    uint32 option_c;
    uint32 side;
    uint32 resource;

    FUNCTION_MARKER(0x800DA910, "SLUS_004.02-BNS-logical-05");
    resource_cache_invalidate(31);
    actor_motion_invalidate(-1);
    actor_identity[1].side = (uint16)1;
    actor_identity[2].side = (uint16)1;
    actor_identity[0].side = (uint16)0;
    state->mode = (mode);
    state->selection_detail = (uint8)0;
    state->options.data.selection.data.modifier = (uint8)0;
    state->preserve_roster = (uint8)0;
    state->selection_transition = (uint8)0;
    state->challenger_active = (uint8)0;
    round_state.timer_disabled = (0);
    match_control.damage_disabled = (0);
    state->progress.data.battle_idx = (0);
    state->progress.data.match_count = (0);
    state->progress.data.round_ticks = (0);
    state->progress.data.carry_ticks = (0);
    state->progress.data.total_ticks = (0);
    match_control.join_locked = (uint16)0;
    option_a = game_settings.continue_character_change;
    option_b = game_settings.quick_select;
    option_c = game_settings.fight_count;
    match_control.demo_active = (uint16)0;
    state->options.data.selection.data.change_character = (uint8)option_a;
    state->options.data.selection.data.quick_select = (uint8)option_b;
    state->round_limit = (uint8)option_c;
    match_control.difficulty = (game_settings.difficulty);
    match_control.round_time_setting = (game_settings.round_time);
    match_control.guard_damage = (game_settings.guard_damage);
    match_control.ai_level = (uint8)0;
    for (idx = 0; idx < 2; ++idx)
    {
        pad_set_rumble_enabled(idx, game_settings.rumble[idx]);
        match_update_selection_modifier(idx);
        actor_health_clear(idx);
        if (game_settings.cursor_hold == 0)
            game_settings.cursor[idx] = (uint8)88;
        match_control.sel_character[(idx * 2) >> 1] = (uint16)22;
        match_control.sel_costume[(idx * 2) >> 1] = (uint16)0;
        match_control.selection_retained[(idx * 2) >> 1] = (uint16)0;
        match_control.human_enabled[(idx * 2) >> 1] = (uint16)0;
    }
    side = (pad ^ 1) & 1;
    match_select_primary(side);
    match_control.human_enabled[(side * 2) >> 1] = (uint16)1;
    replay_reset_control(0);

    switch (mode)
    {
        case 0:
            state->options.data.pause_enabled = (uint8)1;
            state->options.data.join_enabled = (uint8)1;
            state->options.data.reset_selection_on_join = (uint8)0;
            state->options.data.round_hud_variant = (uint8)1;
            state->options.data.draw_winner_policy = (uint8)0;
            state->options.data.restore_health = (uint8)0;
            state->options.data.early_result_policy = (uint8)0;
            state->options.data.defeat_policy = (uint8)1;
            state->options.data.selection.data.skip = (uint8)0;
            match_reset_result_totals();
            break;
        case 1:
            state->options.data.pause_enabled = (uint8)1;
            state->options.data.round_hud_variant = (uint8)1;
            state->options.data.draw_winner_policy = (uint8)1;
            state->options.data.early_result_policy = (uint8)1;
            state->options.data.defeat_policy = (uint8)1;
            state->options.data.selection.data.skip = (uint8)1;
            state->options.data.join_enabled = (uint8)0;
            state->options.data.reset_selection_on_join = (uint8)0;
            state->options.data.restore_health = (uint8)0;
            match_control.human_enabled[1] = (uint16)1;
            match_control.human_enabled[0] = (uint16)1;
            state->variant.result.player[0].half[1] = (uint16)3;
            state->variant.result.player[1].half[1] = (uint16)3;
            state->variant.result.totals.half[0] = (uint16)0;
            state->variant.result.player[0].half[0] = (uint16)0;
            state->variant.result.player[1].half[0] = (uint16)0;
            state->variant.result.opponent.word = (0xFFFFFFFF);
            state->variant.result.recent_idx.word = (0xFFFFFFFF);
            state->variant.result.stage_key.word = (0xFFFFFFFF);
            break;
        case 2:
            state->options.data.pause_enabled = (uint8)1;
            state->options.data.join_enabled = (uint8)1;
            state->options.data.reset_selection_on_join = (uint8)1;
            state->options.data.draw_winner_policy = (uint8)1;
            state->options.data.restore_health = (uint8)1;
            state->options.data.early_result_policy = (uint8)1;
            state->options.data.defeat_policy = (uint8)1;
            state->options.data.selection.data.skip = (uint8)1;
            state->options.data.round_hud_variant = (uint8)0;
            state->round_limit = (uint8)0;
            state->variant.team.team[0].total = (uint8)4;
            state->variant.team.team[1].total = (uint8)4;
            for (idx = 0; idx < 22; ++idx)
                state->variant.team.frequency[21 - idx] = (uint16)0;
            break;
        case 3:
            state->options.data.defeat_policy = (uint8)1;
            state->options.data.pause_enabled = (uint8)0;
            state->options.data.join_enabled = (uint8)0;
            state->options.data.reset_selection_on_join = (uint8)0;
            state->options.data.round_hud_variant = (uint8)0;
            state->options.data.draw_winner_policy = (uint8)0;
            state->options.data.restore_health = (uint8)0;
            state->options.data.early_result_policy = (uint8)0;
            state->options.data.selection.data.skip = (uint8)0;
            state->options.data.selection.data.change_character = (uint8)0;
            match_control.difficulty = (uint16)1;
            state->round_limit = (uint8)1;
            match_control.round_time_setting = (uint16)2;
            match_control.guard_damage = (uint16)0;
            match_reset_result_totals();
            break;
        case 4:
            state->options.data.round_hud_variant = (uint8)1;
            state->options.data.restore_health = (uint8)1;
            state->options.data.early_result_policy = (uint8)1;
            state->options.data.defeat_policy = (uint8)1;
            state->options.data.pause_enabled = (uint8)0;
            state->options.data.join_enabled = (uint8)0;
            state->options.data.reset_selection_on_join = (uint8)0;
            state->options.data.draw_winner_policy = (uint8)0;
            state->options.data.selection.data.skip = (uint8)0;
            match_control.difficulty = (uint16)1;
            state->round_limit = (uint8)0;
            match_control.round_time_setting = (uint16)2;
            match_control.guard_damage = (uint16)0;
            state->variant.result.totals.word = (0);
            state->variant.result.stage_key.word = (0);
            state->variant.result.opponent.word = (0);
            for (idx = 0; idx < 22; ++idx)
                state->variant.result.defeat_count[21 - idx] = (uint16)0;
            state->variant.result.recent_idx.word = (0);
            for (idx = 0; idx < 4; ++idx)
                state->variant.result.recent_character[3 - idx] = (22);
            break;
        case 5:
            state->options.data.pause_enabled = (uint8)1;
            state->options.data.defeat_policy = (uint8)1;
            state->options.data.join_enabled = (uint8)0;
            state->options.data.reset_selection_on_join = (uint8)0;
            state->options.data.round_hud_variant = (uint8)0;
            state->options.data.draw_winner_policy = (uint8)0;
            state->options.data.restore_health = (uint8)0;
            state->options.data.early_result_policy = (uint8)0;
            state->options.data.selection.data.skip = (uint8)0;
            state->round_limit = (uint8)0;
            match_control.round_time_setting = (uint16)5;
            match_control.damage_disabled = (1);
            match_control.guard_damage = (uint16)0;
            goto finish;
        case 6:
            state->options.data.pause_enabled = (uint8)0;
            state->options.data.join_enabled = (uint8)0;
            state->options.data.reset_selection_on_join = (uint8)0;
            state->options.data.round_hud_variant = (uint8)0;
            state->options.data.draw_winner_policy = (uint8)0;
            state->options.data.restore_health = (uint8)0;
            state->options.data.early_result_policy = (uint8)1;
            state->options.data.defeat_policy = (uint8)1;
            state->options.data.selection.data.skip = (uint8)0;
            pad_set_rumble_enabled(0, 0);
            pad_set_rumble_enabled(1, 0);
            match_control.round_time_setting = (uint16)2;
            match_control.demo_active = (uint16)1;
            frontend_select_demo_fighters();
            goto finish;
        case 7:
            state->options.data.pause_enabled = (uint8)1;
            state->options.data.join_enabled = (uint8)1;
            state->options.data.draw_winner_policy = (uint8)1;
            state->options.data.selection.data.skip = (uint8)1;
            state->options.data.reset_selection_on_join = (uint8)0;
            state->options.data.round_hud_variant = (uint8)0;
            state->options.data.restore_health = (uint8)0;
            state->options.data.early_result_policy = (uint8)0;
            state->options.data.defeat_policy = (uint8)0;
            match_control.round_time_setting = (uint16)5;
            match_control.guard_damage = (uint16)0;
            state->variant.result.player[0].half[1] = (uint16)3;
            state->variant.result.player[1].half[1] = (uint16)3;
            state->variant.result.totals.half[0] = (uint16)0;
            state->variant.result.player[0].half[0] = (uint16)0;
            state->variant.result.player[1].half[0] = (uint16)0;
            state->variant.result.opponent.word = (0xFFFFFFFF);
            state->variant.result.recent_idx.word = (0xFFFFFFFF);
            state->variant.result.stage_key.word = (0xFFFFFFFF);
            break;
        case 8:
            state->options.data.pause_enabled = (uint8)1;
            state->options.data.join_enabled = (uint8)0;
            state->options.data.reset_selection_on_join = (uint8)0;
            state->options.data.round_hud_variant = (uint8)0;
            state->options.data.draw_winner_policy = (uint8)0;
            state->options.data.restore_health = (uint8)0;
            state->options.data.early_result_policy = (uint8)0;
            state->options.data.defeat_policy = (uint8)0;
            state->options.data.selection.data.skip = (uint8)0;
            match_control.round_time_setting = (uint16)4;
            state->round_limit = (uint8)0;
            match_control.guard_damage = (uint16)0;
            break;
        default:
            goto finish;
    }
    score_flow_show_usage();
finish:
    if (match_control.round_time_setting >= 5)
        round_state.timer_disabled = (1);
    resource = frontend_match_resource_file(mode);
    state->selection_variant = (uint8)resource;
    game_flow.scr = (uint16)7;
    game_flow.phase = (uint16)0;
    return 0x800B0000;
}

void frontend_draw_background(uint32 draw_mode)
{
    uint32 *ordering;
    uint32 cursor;
    uint32 result;
    uint32 clut;

    FUNCTION_MARKER(0x800DA4BC, "SLUS_004.02-BNS-logical-05");
    switch (draw_mode)
    {
        case 0:
            ordering = graphics_ui_ordering_entry(0);
            cursor = work_memory.packet_cursor;
            result = scr_append_opaque_backdrop(ordering, cursor, 0);
            work_memory.packet_cursor = result;
            return;
        case 1:
        case 7:
            return;
        case 2:
            pad_draw_start_prompt();
            /* Fall through */
        case 3:
            cursor = work_memory.packet_cursor;
            ordering = graphics_ui_ordering_entry(0);
            result = spr_draw_tex_rect(ordering + 7, cursor, 151, 388, 72, 16, 800, 0, 0x7820, 0);
            work_memory.packet_cursor = result;
            /* Fall through */
        case 4:
            frontend_draw_copyright();
            /* Fall through */
        case 5:
            clut = 0x7EA0;
            break;
        case 6:
            clut = 0x7D20;
            break;
        default:
            ordering = graphics_ui_ordering_entry(0);
            cursor = work_memory.packet_cursor;
            result = scr_append_fade(ordering + 7, cursor, 0);
            work_memory.packet_cursor = result;
            return;
    }

    ordering = graphics_ui_ordering_entry(0);
    cursor = work_memory.packet_cursor;
    hd_ui_backdrop_region(0, 128, 256, 0);
    result = spr_draw_tex_rect(ordering, cursor, 0, 0, 128, 256, 512, 0, clut, 128);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = result;
    hd_ui_backdrop_region(128, 128, 256, 0);
    result = spr_draw_tex_rect(ordering, result, 128, 0, 128, 256, 576, 0, clut + 0x40, 128);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = result;
    hd_ui_backdrop_region(0, 112, 256, 0);
    result = spr_draw_tex_rect(ordering, result, 256, 0, 112, 256, 640, 0, clut + 0x80, 128);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = result;
    hd_ui_backdrop_region(0, 128, 224, 0);
    result = spr_draw_tex_rect(ordering, result, 0, 256, 128, 224, 512, 256, clut + 0xC0, 128);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = result;
    hd_ui_backdrop_region(128, 128, 224, 0);
    result = spr_draw_tex_rect(ordering, result, 128, 256, 128, 224, 576, 256, clut + 0x100, 128);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = result;
    hd_ui_backdrop_region(0, 112, 224, 0);
    result = spr_draw_tex_rect(ordering, result, 256, 256, 112, 224, 640, 256, clut + 0x140, 128);
    work_memory.packet_cursor = result;
    hd_ui_backdrop_end();
    if (draw_mode == 5 || draw_mode == 6)
        frame_clock.rebuild_scene = draw_mode == 5 ? FRAME_REBUILD_MAIN_MENU : FRAME_REBUILD_OPTIONS;
}

uint32 frontend_apply_disp_settings(void)
{
    uint32 x;
    uint32 y;

    FUNCTION_MARKER(0x800DA8B4, "SLUS_004.02-BNS-logical-05");
    x = game_settings.scr_x;
    y = game_settings.scr_y;
    gs_set_display_screen(&(PSX_RECT){(sint8)x, (sint8)y, 258, 240});
    return 0x80090000;
}

static uint32 frontend_match_resource_file(uint32 mode)
{
    FUNCTION_MARKER(0x800DAEC8, "SLUS_004.02-BNS-logical-05");
    switch (mode)
    {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 6:
            return 0;
        case 5:
            return 1;
        case 7:
            return 3;
        case 8:
            return 2;
        default:
            return game_exit(1);
    }
}

static const uint32 menu_icon_sq = 0x7ED4E060;
static const uint32 menu_icon_triangle = 0x7ED5E06C;
static const uint32 menu_icon_cross = 0x7ED6E078;
static const uint32 menu_icon_circle = 0x7ED7E084;

uint32 frontend_draw_face_button_icons(uint32 x, uint32 y)
{
    uint32 cursor;
    uint32 *ordering;
    uint32 tex;
    uint32 packed_y = y << 16;

    FUNCTION_MARKER(0x800DC098, "SLUS_004.02-BNS-logical-05");
    cursor = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    tex = menu_icon_sq;
    ordering += 4;
    cursor = graphics_append_native_four_word_packet(ordering, cursor, 0x65000000, (x & 0xFFFF) | packed_y, 0x0014000C, tex);
    cursor = graphics_append_native_draw_mode(ordering, cursor, 31);
    ordering = graphics_ui_ordering_entry(0);
    tex = menu_icon_triangle;
    work_memory.packet_cursor = cursor;
    ordering += 4;
    cursor = graphics_append_native_four_word_packet(ordering, cursor, 0x65000000, ((x + 18) & 0xFFFF) | packed_y, 0x0014000C, tex);
    cursor = graphics_append_native_draw_mode(ordering, cursor, 31);
    ordering = graphics_ui_ordering_entry(0);
    tex = menu_icon_cross;
    work_memory.packet_cursor = cursor;
    ordering += 4;
    cursor = graphics_append_native_four_word_packet(ordering, cursor, 0x65000000, ((x + 36) & 0xFFFF) | packed_y, 0x0014000C, tex);
    cursor = graphics_append_native_draw_mode(ordering, cursor, 31);
    ordering = graphics_ui_ordering_entry(0);
    tex = menu_icon_circle;
    work_memory.packet_cursor = cursor;
    ordering += 4;
    cursor = graphics_append_native_four_word_packet(ordering, cursor, 0x65000000, ((x + 80) & 0xFFFF) | packed_y, 0x0014000C, tex);
    cursor = graphics_append_native_draw_mode(ordering, cursor, 31);
    work_memory.packet_cursor = cursor;
    return cursor;
}

uint32 frontend_draw_selection_highlight(uint32 x, uint32 y, uint32 width, uint32 pulse)
{
    uint32 *ordering;
    uint32 cursor;
    uint32 color;
    uint32 phase;

    FUNCTION_MARKER(0x800DC21C, "SLUS_004.02-BNS-logical-05");
    ordering = graphics_ui_ordering_entry(0);
    cursor = work_memory.packet_cursor;
    ordering += 4;
    if (pulse)
    {
        phase = frame_clock.sampled_tick;
        color = graphics_triangle_wave(phase << 4);
        color = graphics_scale_rgb(0x00FF4020, (color >> 1) + 128);
    }
    else
        color = 0x00FF4020;
    cursor = graphics_append_native_three_word_packet(ordering, cursor, color | 0x60000000, ((x - 3) & 0xFFFF) | ((y - 3) << 16), ((width + 6) & 0xFFFF) | 0x00160000);
    work_memory.packet_cursor = cursor;
    return cursor;
}

uint32 frontend_clear_letterbox(void)
{
    sint16 rect[4];
    uint32 top;
    uint32 width;
    uint32 bottom;
    uint32 remaining;

    FUNCTION_MARKER(0x800DB0A4, "SLUS_004.02-BNS-logical-05");
    top = render_viewport.y;
    width = render_viewport.w;
    if (top)
    {
        rect[0] = 0;
        rect[1] = 0;
        rect[2] = width;
        rect[3] = top;
        image_transfer_enqueue_clear(rect);
        top = render_viewport.y;
    }
    bottom = render_viewport.h;
    bottom += top;
    remaining = 480 - bottom;
    if (remaining == 0)
        return remaining;
    rect[0] = 0;
    rect[1] = bottom;
    rect[2] = width;
    rect[3] = remaining;
    return image_transfer_enqueue_clear(rect);
}

static uint32 frontend_prepare_movie(uint32 selection)
{
    FUNCTION_MARKER(0x800E1F24, "SLUS_004.02-BNS-logical-05");
    return movie_prepare(selection);
}

static uint32 frontend_poll_movie(void)
{
    FUNCTION_MARKER(0x800E1F44, "SLUS_004.02-BNS-logical-05");
    return movie_poll();
}

uint32 frontend_load_texs(void)
{
    uint8 *scratch;
    uint32 initialized_bytes = 32788;

    FUNCTION_MARKER(0x800DB12C, "SLUS_004.02-BNS-logical-05");
    frame_clock_adjust_draw_hold(1);
    scratch = malloc(TIM_DECOMPRESSED_LIMIT);
    tim_load_archive(scratch ? frontend_menu_texs.data : NULL, frontend_menu_texs.bytes, scratch);
    tim_load_archive(scratch ? boot_font_archive.data : NULL, boot_font_archive.size, scratch);
    if (game_settings.alternate_menu_style)
        tim_load_compressed(scratch ? frontend_alternate_tex.data : NULL, frontend_alternate_tex.bytes, scratch, &initialized_bytes);
    free(scratch);
    return frame_clock_adjust_draw_hold(0);
}

void frontend_attract_update(void)
{
    uint32 phase;
    uint32 val;
    uint32 next;
    uint32 *ordering;
    uint32 cursor;
    uint32 result;
    uint32 draw_mode;
    const UI_PACKET_BANK *saved_bank;
    UI_PACKET_BANK packet_bank;
    uint32 buffer;
    uint32 x;
    uint32 y;

    FUNCTION_MARKER(0x800DB1B8, "SLUS_004.02-BNS-logical-05");
    phase = (sint16)game_flow.phase;
    switch (phase)
    {
        case 0:
            x = game_settings.scr_x;
            y = game_settings.scr_y;
            gs_set_display_screen(&(PSX_RECT){(sint8)x, (sint8)y, 258, 240});
            frontend_clear_letterbox();
            frontend_attract.movie_result = (0);
            val = game_flow.frontend_cycle;
            if (val == 2)
            {
                frontend_attract.movie_selection = (1);
                game_flow.phase = (uint16)1;
            }
            else if (val == 3)
                game_flow.phase = (uint16)3;
            else
            {
                frontend_attract.movie_selection = (0);
                game_flow.phase = (uint16)1;
            }
            frontend_attract.draw_mode = (8);
            game_flow.timer = (0);
            break;
        case 1:
            val = frontend_attract.movie_selection;
            frontend_attract.draw_mode = (1);
            frontend_prepare_movie(val & 1);
            game_flow.phase = (uint16)2;
            break;
        case 2:
            do
            {
                result = frontend_poll_movie();
                frontend_attract.movie_result = (result);
                if ((sint32)result > 0)
                    game_flow.phase = (uint16)6;
            } while (media_is_render_held());
            break;
        case 3:
            frontend_attract.draw_mode = (0);
            game_flow.timer = (0);
            game_flow.phase = (uint16)4;
            /* Fall through */
        case 4:
            val = game_flow.timer;
            next = val + 10;
            game_flow.timer = (next);
            if ((sint32)next < 256)
            {
                ordering = graphics_ui_ordering_entry(0);
                cursor = work_memory.packet_cursor;
                result = scr_append_fade(ordering + 3, cursor, (val + 266));
                work_memory.packet_cursor = result;
                break;
            }
            game_flow.timer = (0);
            game_flow.phase = (uint16)5;
            /* Fall through */
        case 5:
            ordering = graphics_ui_ordering_entry(0);
            cursor = work_memory.packet_cursor;
            result = scr_append_fade(ordering + 3, cursor, 512);
            val = game_flow.timer;
            work_memory.packet_cursor = result;
            next = val + 1;
            game_flow.timer = (next);
            if ((sint32)next >= 11)
                game_flow.phase = (uint16)6;
            break;
        case 6:
            frontend_attract.draw_mode = (5);
            game_flow.timer = (256);
            game_flow.phase = (uint16)7;
            /* Fall through */
        case 7:
            val = game_flow.timer;
            if ((sint32)val > 0)
            {
                cursor = work_memory.packet_cursor;
                ordering = graphics_ui_ordering_entry(0);
                game_flow.timer = (val - 3);
                result = scr_append_fade(ordering + 3, cursor, (val + 253));
                work_memory.packet_cursor = result;
            }
            else
            {
                game_flow.timer = (300);
                game_flow.phase = (uint16)8;
            }
            break;
        case 8:
            val = game_flow.timer;
            frontend_attract.draw_mode = (2);
            next = val - 1;
            game_flow.timer = (next);
            if (next == 0)
            {
                game_flow.timer = (256);
                game_flow.phase = (uint16)9;
            }
            break;
        case 9:
            val = game_flow.timer;
            if ((sint32)val > 0)
            {
                cursor = work_memory.packet_cursor;
                ordering = graphics_ui_ordering_entry(0);
                next = val - 8;
                game_flow.timer = (next);
                result = scr_append_fade(ordering + 7, cursor, next);
                work_memory.packet_cursor = result;
            }
            else
            {
                frontend_attract.draw_mode = (8);
                game_flow.phase = (uint16)10;
            }
            break;
        default:
        {
            tim_load_archive(frontend_default_tex.data, frontend_default_tex.bytes, NULL);
        }
            game_flow_advance_cycle();
            frontend_attract.draw_mode = (8);
            frontend_configure_match(6, 0);
            break;
    }

    if (pad_any_start_pressed() || frontend_attract.movie_result == 0xFFFFFFFF)
    {
        game_flow_advance_cycle();
        sound_stop_music_and_voices(1);
        sound_play_effect(0, 19648, 0);
        pad_reset_rumble_events();
        game_flow_start_frontend(4);
        return;
    }
    draw_mode = frontend_attract.draw_mode;
    buffer = frame_clock.draw_bank;
    cursor = work_memory.packet_cursor;
    saved_bank = work_memory.ui_packet_bank;
    if (!gpu_register_packet_range(frontend_menu_packets, sizeof(frontend_menu_packets)))
        abort();
    packet_bank.words = frontend_menu_packets[buffer];
    packet_bank.size = sizeof(frontend_menu_packets[buffer]);
    work_memory.ui_packet_bank = &packet_bank;
    work_memory.packet_cursor = 0;
    frontend_draw_background(draw_mode);
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = cursor;
}

uint32 frontend_select_demo_fighters(void)
{
    uint32 total;
    uint32 idx;
    uint32 flag;
    uint32 mask;
    uint32 character;
    uint32 count;
    uint32 first;
    uint32 second;
    uint32 phase;
    uint32 remainder;
    uint8 candidates[24];

    FUNCTION_MARKER(0x800DAF30, "SLUS_004.02-BNS-logical-05");
    total = 0;
    for (idx = 0; idx < 22; ++idx)
        total += score_usage_total(idx);
    flag = (total & 0x200) != 0;
    mask = game_settings.character_unlocks;
    count = 0;
    for (idx = 0; idx < sizeof(match_demo_roster); ++idx)
    {
        character = match_demo_roster[idx];
        if ((mask & ((uint32)1 << (character & 31))) != 0)
        {
            candidates[count] = character;
            ++count;
        }
    }
    if (count == 0)
    {
        candidates[0] = match_demo_roster[0];
        count = 1;
    }
    first = game_settings.demo_roster_cursor + 1;
    if ((sint32)first >= (sint32)count)
        first = 0;
    phase = frame_clock.sampled_tick & 0xFFF;
    remainder = count == 1 ? phase : phase % (count - 1);
    second = (remainder + first + 1) % count;
    game_settings.demo_roster_cursor = (uint8)first;
    character = candidates[first];
    match_control.sel_costume[0] = (uint16)flag;
    match_control.ai_enabled[0] = 1;
    match_control.sel_character[0] = (uint16)character;
    match_reconcile_costumes(0);
    character = candidates[second];
    match_control.sel_costume[1] = (uint16)flag;
    match_control.ai_enabled[1] = 1;
    match_control.sel_character[1] = (uint16)character;
    return match_reconcile_costumes(1);
}

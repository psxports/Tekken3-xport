#include <stdlib.h>
#include <string.h>

#include "render_scratch.h"
#include "game_flow.h"
#include "boot_assets.h"
#include "game_functions.h"
#include "frontend_assets.h"
#include "hd.h"
#include "multiplayer.h"
#include "psx_gpu.h"

static void game_flow_load_extra(void);
static void game_flow_update_frontend(void);
static uint32 frontend_menu_update(void);
static void game_flow_prepare_match(void);
static RESOURCE_LOAD_REGION frontend_overlay_region(void);

FRONTEND_MENU_STATE frontend_menu;
uint32 frontend_menu_packets[2][FRONTEND_MENU_PACKET_BYTES / sizeof(uint32)];

static const uint8 frontend_namco_copyright[41] = {'%', 'c', '%', 'H', '%', 'V', 'T', 'M', '&', '@', '1', '9', '9', '4', ' ', '1', '9', '9', '5', ' ', '1', '9', '9', '6', ' ', '1', '9', '9', '8', ' ', 'N', 'A', 'M', 'C', 'O', ' ', 'L', 'T', 'D', '.', 0};
static const uint8 frontend_rights_reserved[26] = {'%', 'c', '%', 'H', '%', 'V', 'A', 'L', 'L', ' ', 'R', 'I', 'G', 'H', 'T', 'S', ' ', 'R', 'E', 'S', 'E', 'R', 'V', 'E', 'D', 0};

void frontend_draw_copyright(void)
{
    text_render_native(frontend_namco_copyright, (uint32)6, (uint32)36, (uint32)412);
    text_render_native(frontend_rights_reserved, (uint32)6, (uint32)99, (uint32)432);
}

static const uint8 frontend_menu_text_0[12] = "ARCADE MODE";
static const uint8 frontend_menu_text_1[8] = "VS MODE";
static const uint8 frontend_menu_text_2[17] = "TEAM BATTLE MODE";
static const uint8 frontend_menu_text_3[17] = "TIME ATTACK MODE";
static const uint8 frontend_menu_text_4[14] = "SURVIVAL MODE";
static const uint8 frontend_menu_text_5[17] = "TEKKEN BALL MODE";
static const uint8 frontend_menu_text_6[18] = "TEKKEN FORCE MODE";
static const uint8 frontend_menu_text_7[14] = "PRACTICE MODE";
static const uint8 frontend_menu_text_8[13] = "THEATER MODE";
static const uint8 frontend_menu_text_9[12] = "OPTION MODE";
static const FRONTEND_MENU_ENTRY frontend_menu_entries[] = {
    {frontend_menu_text_0,         0,  0, 5,  0},
    {frontend_menu_text_1,         1,  1, 2,  0},
    {frontend_menu_text_2,         2,  0, 7,  0},
    {frontend_menu_text_3,         3,  0, 6,  0},
    {frontend_menu_text_4,         4,  0, 1,  0},
    {frontend_menu_text_5,         7,  0, 4,  0},
    {frontend_menu_text_6,         8,  0, 8,  0},
    {frontend_menu_text_7,         5,  0, 0,  0},
    {frontend_menu_text_8,         10, 0, 12, 0},
    {frontend_menu_text_9,         9,  0, 9,  0},
#if USE_NET
    {(const uint8 *)"MULTIPLAYER", 11, 0, 2,  0},
#endif
};

GAME_FLOW_STATE game_flow;
const GAME_FLOW_STATE game_flow_defaults = {0, 0, 0, 3, 8, 255, 255, 0, 0, 0};

static uint32 game_flow_update_boot(void)
{
    sint32 state;
    FUNCTION_MARKER(0x800B0708, "SLUS_004.02");
    state = (sint16)game_flow.phase;
    if (!state)
    {
        tim_load_archive(boot_font_archive.data, boot_font_archive.size, NULL);
        game_flow.phase = (uint16)1;
        return 1;
    }
    if (state == 1)
    {
        SetDispMask(1);
        match_control.session.selection_flags = (uint8)255;
        return game_flow_start_frontend(3);
    }
    return 1;
}

static void game_flow_step(void)
{
    uint32 buffer_idx;
    WORK_ORDERING_TABLE *ordering_table;
    ACTOR_RESOURCE_INPUT packet_head;

    music_update();
    frame_clock.i = frame_clock.i + 1;
    if (frame_clock_is_manual() == 0)
        frame_clock.draw_bank = GsGetActiveBuff();
    buffer_idx = frame_clock.draw_bank;
    ordering_table = &work_memory.ordering_tables[buffer_idx];
    work_memory.ordering_table = ordering_table;
    hd_begin_ordering(graphics_game_ordering_tail(ordering_table), buffer_idx);
    frame_clock.rebuild_scene = FRAME_REBUILD_NONE;
    frame_clock.retained_ui_y = 0;
    draw_packets_set_work_base(work_memory.draw_banks[buffer_idx].primary[0]);
    graphics_clear_game_ordering(work_memory.ordering_table);
    graphics_prepare_ui_bank(frame_clock.draw_bank);
    switch ((sint16)game_flow.scr)
    {
        case 0:
            game_flow_update_boot();
            break;
        case 1:
            resource_transition_update();
            break;
        case 2:
            game_flow_update_frontend();
            break;
        case 3:
            frontend_attract_update();
            break;
        case 4:
            frontend_menu_update();
            break;
        case 5:
            option_menu_update();
            break;
        case 6:
            intro_presentation_update();
            break;
        case 7:
            game_flow_prepare_match();
            break;
        case 8:
            match_update();
            break;
        case 9:
            selection_overlay_dispatch();
            break;
        case 10:
            selection_scr_update();
            break;
        case 11:
            ui_transition_update();
            break;
        case 12:
            team_results_update();
            break;
        case 13:
            time_results_update();
            break;
        case 14:
            survival_results_update();
            break;
        case 15:
            force_results_update();
            break;
        case 16:
            score_prepare_scr();
            break;
        case 17:
            score_scr_update();
            break;
        case 18:
            game_flow_load_extra();
            break;
        case 19:
            gallery_update(0, 0);
            break;
        default:
            break;
    }
    packet_head = work_memory.ui_ordering;
    ordering_table = work_memory.ordering_table;
    AddPrims(graphics_game_ordering_entry(ordering_table, 32 / 4), graphics_ordering_tag(packet_head, 0), graphics_ordering_tag(packet_head, 32));
    packet_head = work_memory.secondary_ui_ordering;
    ordering_table = work_memory.ordering_table;
    AddPrims(graphics_game_ordering_entry(ordering_table, 4024 / 4), graphics_ordering_tag(packet_head, 0), graphics_ordering_tag(packet_head, 32));
}

void game_flow_run(void)
{
    enum
    {
        MAX_STEPS_PER_PRESENT = 4,
        MAX_FIELD_DEBT = 8
    };

    uint64 field_cursor;
    sint32 previous_capture;
    FUNCTION_MARKER(0x80028BA0, "SLUS_004.02");
    game_initialize();
    psx_native_set_vblank_present(0);
    field_cursor = xport_frame();
    previous_capture = xport_hd;
    for (;;)
    {
        uint64 field;
        float phase;
        uint32 steps = 0;
        sint32 capture;

        gpu_frame_begin();
        psx_native_poll_events();
        gpu_frame_end();
        capture = xport_hd;
        // schedule logic and interpolate from the same frame timestamp
        phase = xport_frame_fract(&field);
        // keep the current image until the first complete hd ordering can be submitted
        if (capture && !previous_capture && field <= field_cursor)
            capture = 0;
        if (capture != previous_capture)
        {
            field_cursor = capture ? field - 1 : field;
            hd_reset_snapshots();
        }
        else if (field < field_cursor)
        {
            field_cursor = field;
            hd_reseed_snapshots();
        }
        else if (field - field_cursor > MAX_FIELD_DEBT)
        {
            field_cursor = field - 1;
            hd_reseed_snapshots();
        }
        if (previous_capture && !capture)
            hd_restore_software();
        previous_capture = capture;
        while (field_cursor < field && steps < MAX_STEPS_PER_PRESENT)
        {
            uint16 screen = game_flow.scr;
            uint32 pause_owner = round_state.pause.sim_owner;
            uint32 held = round_state.simulation_hold;

            if (!multiplayer_step())
            {
                field_cursor = field;
                break;
            }
            gpu_frame_begin();
            frame_clock_step(capture);
            gpu_frame_end();
            hd_step_begin(capture);
            game_flow_step();
            ++field_cursor;
            ++steps;
            if (screen != game_flow.scr || pause_owner != round_state.pause.sim_owner || held != round_state.simulation_hold)
            {
                hd_reseed_snapshots();
                field_cursor = field;
                break;
            }
        }
        if (capture)
        {
            hd_present_ordering(phase);
        }
        else
        {
            gpu_present();
        }
    }
}

uint32 game_flow_open_extra(uint32 state)
{
    uint32 prev;
    FUNCTION_MARKER(0x8004FF20, "SLUS_004.02");
    frame_clock_set_manual(1);
    prev = (uint8)game_flow.scr;
    game_flow.scr = (uint16)18;
    game_flow.request = (uint8)state;
    game_flow.phase = (uint16)0;
    game_flow.prev_scr = (uint8)prev;
    return 0x800B0000;
}

static void game_flow_load_extra(void)
{
    uint32 state;
    FUNCTION_MARKER(0x8004FF74, "SLUS_004.02");
    frame_clock_set_manual(0);
    pad_reset_rumble_events();
    resource_cache_invalidate(31);
    actor_motion_invalidate(-1);
    state = game_flow.request;
    resource_schedule_overlay(state == 19 ? 8 : 9);
    resource_transition(state, 0);
}

uint32 game_flow_start_frontend(uint32 mode)
{
    uint32 transitioned = 0;
    uint32 prev;
    FUNCTION_MARKER(0x8004F8F8, "SLUS_004.02");
    multiplayer_end();
    frame_clock_set_manual(1);
    if (mode == 3)
    {
        uint32 buttons = pad_input.held[0];
        uint32 selection = game_settings.intro_selection;
        if (buttons & 0xFFF3)
            buttons = 0;
        if (game_settings.intro_limit && buttons)
        {
            if (buttons == 8)
                selection = 0;
            else if (buttons == 4)
                selection = 1;
            else if (buttons == 12)
                selection = 2;
            if (game_settings.intro_limit >= selection)
                game_flow.frontend_cycle = (uint8)1;
            else
                selection = game_settings.intro_selection;
        }
        else if (game_flow.frontend_cycle == 1)
            ++selection;
        if (game_settings.intro_limit < selection)
            selection = 0;
        game_settings.intro_selection = ((uint8)selection);
        transitioned = 1;
        if (game_flow.frontend_cycle == 1)
            mode = 6;
        else
            transitioned = 0;
    }
    game_flow.request = ((uint8)mode);
    game_flow.intro_sel = ((uint8)transitioned);
    prev = (uint8)game_flow.scr;
    game_flow.scr = (uint16)2;
    game_flow.phase = (uint16)0;
    game_flow.prev_scr = ((uint8)prev);
    return 0x800B0000;
}

static void game_flow_update_frontend(void)
{
    uint32 phase;
    uint32 draw_mode = 3;
    uint32 fade = 0;
    uint32 val;
    uint32 old;
    FUNCTION_MARKER(0x8004FA60, "SLUS_004.02");
    if (game_flow.save_load_attempted)
    {
        sint32 cur = (sint16)game_flow.phase;
        if (cur >= 6 && cur < 11 && pad_any_start_pressed())
        {
            sound_play_effect(0, 19648, 0);
            game_flow_start_frontend(4);
            return;
        }
    }
    phase = (sint16)game_flow.phase;
    switch (phase)
    {
        case 0:
            work_memory_configure(0);
            frame_clock_set_manual(0);
            val = game_flow.prev_scr;
            match_control.demo_active = (uint16)1;
            if (val - 2 >= 4 || game_flow.frontend_phase >= 4)
                game_flow.frontend_phase = (uint8)0;
            val = game_flow.intro_sel;
            old = game_flow.prev_intro_sel;
            if (val != old)
            {
                val = game_flow.intro_sel;
                game_flow.frontend_phase = (uint8)0;
                game_flow.prev_intro_sel = ((uint8)val);
            }
            game_flow.phase = (uint16)5;
            val = game_flow.request;
            if (val != 6 && (val != 3 || game_flow.frontend_cycle == 3))
                game_flow.phase = (uint16)1;
            break;
        case 1:
            if (!game_flow.frontend_phase)
            {
                sint32 file = game_flow.intro_sel ? 7 : 5;
                resource_load_begin(frontend_overlay_region(), file);
                game_flow.frontend_phase = (uint8)0;
            }
            game_flow.phase = (uint16)2;
            goto phase_two;
        case 2:
        phase_two:
            game_save_flush_autosave();
            game_flow.phase = (uint16)3;
            goto phase_three;
        case 3:
        phase_three:
            if (!game_flow.frontend_phase)
            {
                if (resource_load_poll())
                    break;
                if (game_flow.intro_sel)
                    intro_showcase_load_resources();
                else
                    frontend_load_texs();
                game_flow.frontend_phase = (uint8)2;
            }
            game_flow.phase = (uint16)4;
            goto phase_four;
        case 4:
        phase_four:
            if (game_flow.frontend_phase < 3)
            {
                if (game_flow.intro_sel)
                {
                    if (resource_load_poll())
                        break;
                    intro_showcase_start_music();
                }
                game_flow.frontend_phase = (uint8)3;
            }
            game_flow.phase = (uint16)12;
            break;
        case 5:
            if (!game_flow.frontend_phase)
            {
                sint32 file = game_flow.intro_sel ? 7 : 5;
                resource_load_begin(frontend_overlay_region(), file);
                game_flow.frontend_phase = (uint8)0;
            }
            game_flow.timer = (0);
            game_flow.phase = (uint16)6;
            goto phase_six;
        case 6:
        phase_six:
            old = game_flow.timer;
            fade = old << 3;
            val = old + 1;
            game_flow.timer = (val);
            draw_mode = 0;
            if ((sint32)val >= 33)
            {
                draw_mode = 1;
                val = frame_clock.sampled_tick;
                game_flow.phase = (uint16)7;
                game_flow.timer = (val);
            }
            break;
        case 7:
            if (!game_flow.save_load_attempted)
            {
                game_save_load_boot();
                game_flow.save_load_attempted = (uint8)1;
            }
            else
                game_save_flush_autosave();
            game_flow.phase = (uint16)8;
            goto phase_eight;
        case 8:
        phase_eight:
            draw_mode = 1;
            if (!game_flow.frontend_phase)
            {
                if (resource_load_poll())
                    break;
                if (game_flow.intro_sel)
                    intro_showcase_load_resources();
                else
                    frontend_load_texs();
                game_flow.frontend_phase = (uint8)2;
            }
            game_flow.phase = (uint16)9;
            goto phase_nine;
        case 9:
        phase_nine:
            draw_mode = 1;
            if (game_flow.frontend_phase < 3)
            {
                if (game_flow.intro_sel)
                {
                    if (resource_load_poll())
                        break;
                    intro_showcase_start_music();
                }
                game_flow.frontend_phase = (uint8)3;
            }
            val = frame_clock.sampled_tick;
            old = game_flow.timer;
            if (val - old >= 91)
            {
                game_flow.timer = (32);
                game_flow.phase = (uint16)10;
            }
            break;
        case 10:
            old = game_flow.timer;
            fade = old << 3;
            val = old - 1;
            game_flow.timer = (val);
            draw_mode = 0;
            if ((sint32)val <= 0)
            {
                draw_mode = 2;
                game_flow.timer = (0);
                game_flow.phase = (uint16)11;
            }
            break;
        case 11:
            draw_mode = 2;
            game_flow.phase = (uint16)12;
            goto phase_twelve;
        case 12:
        phase_twelve:
            if (game_save_draw_notice())
                return;
            game_flow.phase = (uint16)0;
            game_flow.scr = (game_flow.request);
            break;
        default:
            break;
    }
    scr_draw_namco_presents(draw_mode, (sint32)fade);
}

uint32 game_flow_is_cycle_active(void)
{
    FUNCTION_MARKER(0x8004F89C, "SLUS_004.02");
    return game_flow.frontend_cycle != 3;
}

uint32 game_flow_skip_cycle(void)
{
    uint32 val;
    uint32 result;
    FUNCTION_MARKER(0x8004F8B4, "SLUS_004.02");
    do
    {
        val = game_flow.frontend_cycle + 1;
        if (val >= 4)
            val = 0;
        game_flow.frontend_cycle = (uint8)(val);
        result = game_flow.frontend_cycle ^ 3;
    } while (result == 0);
    return result;
}

uint32 game_flow_advance_cycle(void)
{
    uint32 val;
    uint32 result;

    FUNCTION_MARKER(0x8004F870, "SLUS_004.02");
    val = game_flow.frontend_cycle + 1;
    result = val < 4;
    if (result == 0)
        val = 0;
    game_flow.frontend_cycle = (uint8)(val);
    return result;
}

static void frontend_highlight_band(uint32 center, uint32 top, uint32 radius, uint32 height, uint32 color)
{
    uint32 *ordering = graphics_ui_ordering_entry(0) + 2;
    uint32 cursor = work_memory.packet_cursor;
    uint32 bottom = (top + height) << 16;
    uint32 left = center - radius;
    uint32 right = center + radius;
    top <<= 16;
    cursor = graphics_append_native_gouraud_quad(ordering, cursor, 0x38000000, color, 0, color, top | left, top | center, bottom | left, bottom | center);
    work_memory.packet_cursor = cursor;
    work_memory.packet_cursor = graphics_append_native_gouraud_quad(ordering, cursor, color | 0x38000000, 0, color, 0, top | center, top | right, bottom | center, bottom | right);
}

void frontend_menu_highlight(uint32 center, uint32 top, uint32 radius, uint32 height, uint32 intensity)
{
    uint32 dark = graphics_scale_rgb(0x00C0C0C0, intensity);
    uint32 light = graphics_scale_rgb(0x00F8F8F8, intensity);
    frontend_highlight_band(center, top, radius, 2, light);
    frontend_highlight_band(center, top + height - 2, radius, 2, light);
    frontend_highlight_band(center, top, radius - 8, height, dark);
}

static uint32 frontend_menu_update(void)
{
    uint32 buttons;
    uint32 directions;
    uint32 val;
    uint32 first;
    uint32 second;
    uint32 missing_pad;
    sint32 phase;
    uint32 x;
    uint32 y;
    const FRONTEND_MENU_ENTRY *src;
    const uint8 *label;
    FRONTEND_MENU_ENTRY *dst;
    uint32 flags;
    uint32 count;
    uint32 idx;
    uint32 sel;
    uint32 next;
    uint32 step;
    uint32 scroll;
    uint32 negative;
    uint32 *ordering;
    uint32 cursor;
    uint32 saved_cursor;
    const UI_PACKET_BANK *saved_bank;
    UI_PACKET_BANK packet_bank;
    uint32 buffer;
    uint8 *label_end;
    uint8 *text_buffer;
    const FRONTEND_MENU_ENTRY *entry;
    uint32 len;
    uint32 locked;
    uint32 color;
    PSX_RECT rect;

    FUNCTION_MARKER(0x800DB5B4, "SLUS_004.02-BNS-logical-05");
    first = pad_input.pressed[0];
    second = pad_input.pressed[1];
    x = pad_input.repeated[0];
    y = pad_input.repeated[1];
    buttons = first | second;
    directions = x | y;
    missing_pad = pad_is_connected(0) == 0 || pad_is_connected(1) == 0;
    phase = (sint16)game_flow.phase;
    switch (phase)
    {
        case 0:
            x = game_settings.scr_x;
            y = game_settings.scr_y;
            gs_set_display_screen(&(PSX_RECT){(sint8)x, (sint8)y, 258, 240});
            frontend_clear_letterbox();
            pad_reset_rumble_events();
            frame_clock_adjust_draw_hold(1);
            {
                uint8 *scratch = NULL;
                uint32 initialized_bytes = FRONTEND_TIM_DECODED_BYTES;
                const uint8 *data = frontend_default_tex.data;

                if (game_settings.alternate_menu_style)
                {
                    scratch = malloc(TIM_DECOMPRESSED_LIMIT);
                    if (!scratch)
                        data = NULL;
                }
                tim_load_archive(data, frontend_default_tex.bytes, scratch);
                if (game_settings.alternate_menu_style)
                    tim_load_compressed(scratch ? frontend_alternate_tex.data : NULL, frontend_alternate_tex.bytes, scratch, &initialized_bytes);
                free(scratch);
            }
            frame_clock_adjust_draw_hold(0);
            match_control.human_enabled[1] = (uint16)0;
            match_control.human_enabled[0] = (uint16)0;
            key_config_apply_mapping(0);
            key_config_apply_mapping(1);
            src = frontend_menu_entries;
            dst = frontend_menu.entries;
            count = 0;
            frontend_menu.locked = 0;
            for (idx = 0; idx < sizeof(frontend_menu_entries) / sizeof(*src); ++idx)
            {
                *dst = *src;
                dst->newly_unlocked = 0;
                val = src->mode;
                if (val == 7)
                    val = game_settings.ball_unlocked;
                else if (val == 10)
                    val = game_settings.ending_gallery_unlocked;
                else
                    val = 3;
                if (val)
                {
                    if (val < 3)
                        dst->newly_unlocked = 1;
                    ++count;
                    ++dst;
                }
                ++src;
            }
            val = frontend_menu.select_options;
            frontend_menu.count = count;
            if (val)
            {
                sel = 0;
                entry = frontend_menu.entries;
                frontend_menu.select_options = (uint8)0;
                if ((sint32)count > 0)
                {
                    do
                    {
                        if (entry->mode == 9)
                            break;
                        ++sel;
                        ++entry;
                    } while ((sint32)sel < (sint32)count);
                }
                if ((sint32)sel >= 11)
                    sel = 0;
                frontend_menu.sel = (uint8)sel;
            }
            game_flow.timer = (0);
            frontend_menu.scroll = 0;
            frontend_menu.highlight = 0;
            game_flow.phase = (uint16)1;
            break;
        case 1:
            if (multiplayer_menu(first, x))
            {
                if (!multiplayer_visible() && !multiplayer_active())
                {
                    game_flow.phase = 0;
                    return 0x800B0000;
                }
                break;
            }
            val = game_flow.timer;
            if ((sint32)val >= 2)
                SetDispMask(1);
            val = game_flow.timer + 1;
            game_flow.timer = (val);
            if ((sint32)val >= 481)
            {
                frontend_menu.locked = 1;
                game_flow.phase = (uint16)3;
                break;
            }
            step = ((directions >> 14) & 1) - ((directions >> 12) & 1);
            sel = frontend_menu.sel;
            count = frontend_menu.count;
            if (sel >= count)
                sel = 0;
            for (;;)
            {
                next = sel + step;
                if (next < count)
                    sel = next;
                else
                    sel = count - (sel + 1);
                scroll = frontend_menu.scroll;
                frontend_menu.scroll = (scroll + (((step << 3) - step) << 2));
                flags = frontend_menu.entries[sel].requires_two_pads;
                if (flags != 1 || missing_pad != 1)
                    break;
                if (step == 0)
                    step = 1;
            }
            frontend_menu.sel = (uint8)sel;
            if (step)
            {
                game_flow.timer = (8);
                sound_play_effect(0, 21612, 0);
            }
            if (buttons & 0x8F0)
            {
                sound_play_effect(0, 19847, 0);
                frontend_menu.locked = 1;
                frontend_menu.scroll = 0;
                frontend_menu.highlight = 256;
                first = pad_input.pressed[0];
                frontend_menu.input_mask = 0;
                if (first & 0x8F0)
                    frontend_menu.input_mask = 1;
                second = pad_input.pressed[1];
                if (second & 0x8F0)
                    frontend_menu.input_mask = (frontend_menu.input_mask | 2);
                game_flow.phase = (uint16)2;
            }
            break;
        case 2:
            sel = frontend_menu.sel;
            val = frontend_menu.entries[sel].mode;
            if (val == 11)
            {
                frontend_menu.locked = 0;
                game_flow.phase = 1;
                multiplayer_open();
            }
            else if (val == 9)
                game_flow_start_frontend(5);
            else if (val == 10)
            {
                first = game_settings.ending_gallery_unlocked;
                if (first < 3)
                    game_settings.ending_gallery_unlocked = (uint8)(first + 1);
                match_control.input_mask = (uint16)0;
                game_flow_open_extra(19);
            }
            else
            {
                if (val == 7)
                {
                    first = game_settings.ball_unlocked;
                    if (first < 3)
                        game_settings.ball_unlocked = (uint8)(first + 1);
                }
                frontend_configure_match(val, frontend_menu.input_mask);
            }
            SetDispMask(1);
            break;
        case 3:
            game_flow_start_frontend(3);
            break;
        default:
            break;
    }

    rect.w = 368;
    rect.h = 480;
    ordering = graphics_ui_ordering_entry(0);
    buffer = frame_clock.draw_bank;
    saved_cursor = work_memory.packet_cursor;
    rect.x = 0;
    rect.y = 0;
    saved_bank = work_memory.ui_packet_bank;
    if (!gpu_register_packet_range(frontend_menu_packets, sizeof(frontend_menu_packets)))
        abort();
    packet_bank.words = frontend_menu_packets[buffer];
    packet_bank.size = sizeof(frontend_menu_packets[buffer]);
    work_memory.ui_packet_bank = &packet_bank;
    cursor = 0;
    work_memory.packet_cursor = cursor;
    if (multiplayer_visible())
    {
        multiplayer_draw();
        work_memory.ui_packet_bank = saved_bank;
        work_memory.packet_cursor = saved_cursor;
        return 0x800B0000;
    }
    cursor = graphics_append_native_draw_area(ordering + 7, cursor, &rect);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = cursor;
    cursor = graphics_append_native_gouraud_quad(ordering + 7, cursor, 0x3AE0E0E0, 0x00E0E0E0, 0, 0, 0x013C0044, 0x013C012C, 0x01580044, 0x0158012C);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = cursor;
    cursor = graphics_append_native_gouraud_quad(ordering + 7, cursor, 0x3A000000, 0, 0x00F8F8F8, 0x00F8F8F8, 0x01940044, 0x0194012C, 0x01B00044, 0x01B0012C);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = cursor;
    cursor = graphics_append_native_draw_mode(ordering + 7, cursor, 64);
    scroll = frontend_menu.scroll;
    work_memory.packet_cursor = cursor;
    if (scroll)
    {
        negative = (sint32)scroll < 0;
        if (negative)
            scroll = 0 - scroll;
        scroll -= (uint32)((sint32)(scroll + 3) >> 2);
        if ((sint32)scroll <= 0)
            scroll = 0;
        if (negative)
            scroll = 0 - scroll;
    }
    sel = frontend_menu.sel;
    frontend_menu.scroll = scroll;
    y = scroll + 278;
    if (sel < 3)
        sel = sel - 3 + frontend_menu.count;
    else
        sel -= 3;
    text_buffer = render_workspace.text_buffer;
    label_end = text_copy_to_buffer(text_buffer, text_format_prefix);
    for (idx = 0; idx < 7; ++idx)
    {
        count = frontend_menu.count;
        if (count)
            sel %= count;
        entry = &frontend_menu.entries[sel];
        label = entry->text;
        text_copy_to_buffer(label_end, label);
        len = (uint32)strlen((const char *)label_end);
        x = 184 - (uint32)((sint32)(len * 13) >> 1);
        locked = frontend_menu.locked;
        color = entry->color;
        if (locked == 0 && entry->newly_unlocked && (frame_clock.sampled_tick & 3) == 0)
            color = 14;
        text_render_native(text_buffer, color, (uint32)1, x, y);
        ++sel;
        y += 28;
    }
    cursor = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    rect.x = 48;
    rect.y = 316;
    rect.w = 320;
    rect.h = 116;
    cursor = graphics_append_native_draw_area(ordering + 7, cursor, &rect);
    scroll = frontend_menu.scroll;
    work_memory.packet_cursor = cursor;
    if (scroll)
        frontend_menu.highlight = 0;
    else
    {
        val = frontend_menu.highlight + 24;
        frontend_menu.highlight = val;
        if ((sint32)val >= 257)
            frontend_menu.highlight = 256;
        frontend_menu_highlight(184, 360, 184, 28, frontend_menu.highlight);
    }
    frontend_draw_background(5);
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = saved_cursor;
    return 0x800B0000;
}

uint32 game_flow_open_transition(void)
{
    FUNCTION_MARKER(0x800524EC, "SLUS_004.02");
    game_flow.scr = (uint16)11;
    game_flow.phase = (uint16)0;
    return frame_clock_set_manual(1);
}

uint32 game_flow_open_score_scr(void)
{
    FUNCTION_MARKER(0x80050190, "SLUS_004.02");
    frame_clock_set_manual(1);
    game_flow.scr = (uint16)16;
    game_flow.phase = (uint16)0;
    return 0x800B0000;
}

static void game_flow_prepare_match(void)
{
    sint32 phase;
    FUNCTION_MARKER(0x80050318, "SLUS_004.02");
    phase = (sint16)game_flow.phase;
    if (phase == 0)
    {
        frame_clock_set_manual(1);
        game_flow.phase = (uint16)1;
    }
    else if (phase == 1)
    {
        frame_clock_set_manual(0);
        game_flow.phase = (uint16)2;
    }
    else if (phase == 2)
    {
        uint32 file = match_control.session.selection_variant;
        uint32 prev = match_control.session.selection_flags;
        if (file != prev)
        {
            match_control.session.selection_flags = ((uint8)file);
            resource_schedule_main(file);
            resource_transition(7, 2);
        }
        game_flow.phase = (uint16)3;
    }
    else if (phase == 3)
    {
        uint32 state = match_control.session.mode;
        uint32 mode = state == 7 ? 2 : state == 8 ? 3 : 1;
        work_memory_configure(mode);
        game_flow.scr = (uint16)8;
        game_flow.phase = (uint16)0;
    }
}

uint32 game_flow_poll_frontend_reset(void)
{
    uint32 first;
    uint32 second;
    FUNCTION_MARKER(0x8005101C, "SLUS_004.02");
    if (match_control.session.mode == 6)
    {
        first = pad_input.pressed[0];
        second = pad_input.pressed[1];
        if (!((first | second) & 0x800))
            return 0;
    }
    else
    {
        first = pad_input.held[0] & 0xFFF3;
        second = pad_input.held[1] & 0xFFF3;
        if (first == 0x900 && (pad_input.pressed[0] & 0x100))
            goto reset;
        if (second == 0x900 && (pad_input.pressed[1] & 0x100))
            goto reset;
        if (round_state.pause.menu_action != 3)
            return 0;
    }
reset:
    round_state.pause.menu_action = (uint8)0;
    media_init();
    sound_stop_music_and_voices(1);
    pad_reset_rumble_events();
    sound_play_transition_effect();
    game_flow_start_frontend(4);
    return 1;
}

static RESOURCE_LOAD_REGION frontend_overlay_region(void)
{
    FUNCTION_MARKER(0x80052B7C, "SLUS_004.02");
    return RESOURCE_LOAD_OVERLAY;
}

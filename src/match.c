#include <stdlib.h>

#include "match.h"
#include "game_functions.h"
#include "psx_gpu.h"

static void match_publish_result(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
static void match_finish_arcade_result(MATCH_SESSION *state);
static uint32 match_finish_versus_result(MATCH_SESSION *state);
static void match_finish_time_attack_result(MATCH_SESSION *state);
static void match_finish_survival_result(MATCH_SESSION *state);
static uint32 match_prepare_survival_opponent(MATCH_SESSION *state);
static void match_arcade_build_roster(MATCH_SESSION *state);
static void match_arcade_prepare_opponent(MATCH_SESSION *state);
static uint32 match_arcade_select_final_boss(MATCH_LADDER_ENTRY *rows);
static uint32 match_update_special_selection_status(void);

static const uint8 match_game_over_format[18] = "%c%f%H%VGAME OVER";
static const uint8 match_challenger_format[39] = {37, 99, 37, 102, 37, 72, 37, 86, 65, 32, 78, 69, 87, 32, 67, 72, 65, 76, 76, 69, 78, 71, 69, 82, 10, 32, 32, 32, 32, 32, 69, 78, 84, 69, 82, 83, 33, 33, 0};
static const uint8 match_continue_format[21] = "%c%f%H%VCONTINUE? %d";

MATCH_CONTROL_STATE match_control;

typedef struct MATCH_ARCADE_COMMAND
{
    sint16 tick, opcode;
    uint16 argument, first_frame, last_frame;
} MATCH_ARCADE_COMMAND;

typedef struct MATCH_ARCADE_ACTOR
{
    uint16 active, animation, last_frame, frame;
} MATCH_ARCADE_ACTOR;

typedef struct MATCH_ARCADE_SCENE
{
    const MATCH_ARCADE_COMMAND *script;
    uint32 phase, ticks, pause_flags, fade_enabled, fade_level, fade_step;
    MATCH_ARCADE_ACTOR actors[2];
    uint32 camera_ready, hide_objects;
} MATCH_ARCADE_SCENE;

static MATCH_ARCADE_SCENE match_arcade_scene;
static TILE match_arcade_tiles[2];

static const MATCH_ARCADE_COMMAND match_arcade_script_first[5] = {
    {2,   6,  0,    0, 0  },
    {10,  2,  2228, 0, 255},
    {10,  3,  2227, 0, 255},
    {192, 5,  4,    0, 0  },
    {256, -1, 0,    0, 0  },
};

static const MATCH_ARCADE_COMMAND match_arcade_script_second[5] = {
    {2,   6,  0,    0, 0  },
    {10,  3,  2228, 0, 255},
    {10,  2,  2227, 0, 255},
    {192, 5,  4,    0, 0  },
    {256, -1, 0,    0, 0  },
};

const uint8 match_demo_roster[14] = {1, 8, 0, 3, 2, 7, 6, 9, 4, 5, 13, 10, 12, 18};

static uint32 match_prepare_actors(uint32 character0, uint32 enabled0, uint32 variant0, uint32 character1, uint32 enabled1, uint32 variant1);
static uint32 match_begin_continue(void);
static uint32 match_poll_continue(uint32 side);
static void match_begin_arcade_scene(void);
static uint32 match_update_arcade_scene(void);

static uint32 match_uses_main_selection(void)
{
    FUNCTION_MARKER(0x80050F1C, "SLUS_004.02");
    return (match_control.session.options.data.selection.word & 0xFFFF00FF) != 0;
}

static uint32 match_update_frame(void)
{
    const ACTOR_IDENTITY *opponent;
    const ACTOR_IDENTITY *first, *second, *third;
    uint32 val, mode, frame0, frame1;
    FUNCTION_MARKER(0x8002AE58, "SLUS_004.02");
    if (match_control.session.mode == 8)
    {
        force_prepare_frame_actors(&first, &second, &third);
    }
    else
    {
        if (!actor_combat[0].ai_enabled)
        {
            first = &actor_identity[0];
            second = &actor_identity[1];
        }
        else
        {
            first = &actor_identity[1];
            second = &actor_identity[0];
        }
        third = &actor_identity[2];
        val = (uint32)(second - actor_identity);
        actor_routing[(uint32)(first - actor_identity)].default_peer = ((uint8)val);
        val = (uint32)(first - actor_identity);
        actor_routing[(uint32)(second - actor_identity)].default_peer = ((uint8)val);
        val = (uint32)(second - actor_identity);
        actor_identity[(uint32)(first - actor_identity)].opponent_slot = ((uint8)val);
        val = (uint32)(first - actor_identity);
        actor_identity[(uint32)(second - actor_identity)].opponent_slot = ((uint8)val);
    }
    if (!frame_clock.catch_up_frame)
        round_update_pause();
    val = round_state.simulation_hold;
    round_state.replay_step = (1);
    if (val || round_state.pause.sim_owner)
    {
        if (round_state.replay_state)
        {
            stage_scene_draw_frame(&actor_identity[0], &actor_identity[1]);
            actor_render_update_actors(&actor_identity[0], &actor_identity[1], &actor_identity[2]);
            stage_scene_draw_objects();
            effects_emit_animation(&actor_identity[0], 0);
            effects_emit_animation(&actor_identity[1], 0);
            effects_update_and_draw(0);
            attack_history_update(0);
        }
        else
        {
            hud_update_round_disp(&actor_identity[0], &actor_identity[1]);
            stage_scene_draw_frame(&actor_identity[0], &actor_identity[1]);
            actor_render_update_actors(&actor_identity[0], &actor_identity[1], &actor_identity[2]);
            stage_scene_draw_objects();
            effects_update_and_draw(0);
            mode = match_control.session.mode;
            if (mode == 8)
            {
                force_update();
                mode = match_control.session.mode;
            }
            if (mode == 7)
                ball_update_gameplay(&actor_identity[0], &actor_identity[1], 0);
            if (!match_control.session.challenger_active && match_control.session.mode != 5)
                round_update_pause_scr(round_state.pause.sim_owner);
            ground_effects_tick(0);
            particles_tick(0);
            actor_update_input(&actor_identity[0]);
            actor_update_input(&actor_identity[1]);
            if (match_control.session.mode == 8)
                actor_update_input(&actor_identity[2]);
            actor_update_button_latches(&actor_identity[0]);
        }
        goto finish;
    }
    round_apply_reset();
    val = replay_update();
    round_state.replay_state = (val);
    round_update();
    if (round_state.replay_state)
    {
        val = replay_is_even_step();
        round_state.replay_step = (val);
        if (match_control.session.mode != 5 && (match_pressed_buttons() & 0x800))
        {
            replay_request_stop();
            round_state.skip_requested = (1);
        }
        if (match_control.session.mode == 7)
            camera_update(&actor_identity[0], &actor_identity[1], &round_state.presentation_phase, 1);
        else
            camera_update_approach_view();
        camera_update_shake();
        stage_scene_draw_frame(&actor_identity[0], &actor_identity[1]);
        actor_render_update_actors(&actor_identity[0], &actor_identity[1], &actor_identity[2]);
        stage_scene_draw_objects();
        effects_emit_animation(&actor_identity[0], round_state.replay_step);
        effects_emit_animation(&actor_identity[1], round_state.replay_step);
        effects_update_and_draw(round_state.replay_step);
        pad_collect_combat_rumble();
        attack_history_update(round_state.replay_step);
        if (match_control.session.mode == 7)
            ball_update_gameplay(&actor_identity[0], &actor_identity[1], 0);
        goto finish;
    }
    hud_update_round_disp(&actor_identity[0], &actor_identity[1]);
    camera_update(&actor_identity[0], &actor_identity[1], &round_state.presentation_phase, 1);
    actor_update_input_orientation(first, second);
    actor_update_input_orientation(second, first);
    if (match_control.session.mode == 8)
        actor_update_input_orientation(third, first);
    camera_update_shake();
    stage_scene_draw_frame(&actor_identity[0], &actor_identity[1]);
    actor_contact_begin_frame(&actor_identity[0]);
    actor_contact_begin_frame(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_contact_begin_frame(&actor_identity[2]);
    actor_motion_update_frame();
    val = round_count_flagged_actors();
    round_state.flagged_actor_count = (val);
    if (match_control.session.mode == 7)
    {
        ball_update_player_control(&actor_identity[0]);
        ball_update_player_control(&actor_identity[1]);
    }
    actor_update_contact_frame(match_control.session.mode == 8 ? 3 : 2);
    actor_update_physics(&actor_identity[0]);
    actor_update_physics(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_update_physics(&actor_identity[2]);
    actor_contact_sample_origin(&actor_identity[0]);
    actor_contact_sample_origin(&actor_identity[1]);
    if (match_control.session.mode - 7 < 2)
        actor_contact_sample_origin(&actor_identity[2]);
    actor_render_update_actors(&actor_identity[0], &actor_identity[1], &actor_identity[2]);
    actor_constrain_pos(&actor_identity[0]);
    actor_constrain_pos(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_constrain_pos(&actor_identity[2]);
    actor_update_link_state();
    actor_apply_linked_pos(&actor_identity[0]);
    actor_apply_linked_pos(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_apply_linked_pos(&actor_identity[2]);
    actor_update_correction_limits();
    stage_scene_draw_objects();
    effects_emit_animation(&actor_identity[0], 1);
    effects_emit_animation(&actor_identity[1], 1);
    effects_update_and_draw(round_state.replay_step);
    pad_collect_combat_rumble();
    actor_contact_update_root_motion(&actor_identity[0]);
    actor_contact_update_root_motion(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_contact_update_root_motion(&actor_identity[2]);
    actor_contact_update_geometry(&actor_identity[0]);
    actor_contact_update_geometry(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_contact_update_geometry(&actor_identity[2]);
    actor_contact_update_body_radii(&actor_identity[0]);
    actor_contact_update_body_radii(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_contact_update_body_radii(&actor_identity[2]);
    actor_reset_body_contacts();
    if ((sint32)round_state.presentation_phase < 3)
    {
        actor_contact_resolve_pair(&actor_identity[0], &actor_identity[1]);
        if (match_control.session.mode == 8)
        {
            actor_contact_resolve_pair(&actor_identity[0], &actor_identity[2]);
            actor_contact_resolve_pair(&actor_identity[1], &actor_identity[2]);
        }
    }
    actor_contact_reset_results(&actor_identity[0]);
    actor_contact_reset_results(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_contact_reset_results(&actor_identity[2]);
    actor_contact_update_hit(first, second);
    actor_contact_update_hit(second, first);
    if (match_control.session.mode == 8)
    {
        actor_contact_update_hit(first, third);
        actor_contact_update_hit(third, first);
        actor_contact_update_hit(second, third);
        actor_contact_update_hit(third, second);
    }
    actor_contact_sample_delta(&actor_identity[0]);
    actor_contact_sample_delta(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_contact_sample_delta(&actor_identity[2]);
    actor_motion_update_hit_commands();
    if (match_control.session.mode == 7)
        ball_update_gameplay(&actor_identity[0], &actor_identity[1], 0);
    actor_update_animation_events(&actor_identity[0]);
    actor_update_animation_events(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_update_animation_events(&actor_identity[2]);
    actor_reset_hit_reaction(&actor_identity[0]);
    actor_reset_hit_reaction(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_reset_hit_reaction(&actor_identity[2]);
    actor_health_apply_damage(&actor_identity[0]);
    actor_health_apply_damage(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_health_apply_damage(&actor_identity[2]);
    if (actor_combat[0].active)
    {
        opponent = actor_select_peer(&actor_identity[0]);
        actor_update_sound_events(&actor_identity[0], opponent);
    }
    if (actor_combat[1].active)
    {
        opponent = actor_select_peer(&actor_identity[1]);
        actor_update_sound_events(&actor_identity[1], opponent);
    }
    if (match_control.session.mode == 8 && actor_combat[2].active)
    {
        opponent = actor_select_peer(&actor_identity[2]);
        actor_update_sound_events(&actor_identity[2], opponent);
    }
    if (!round_is_finish_presentation())
    {
        particles_update_history();
        ground_effects_update_active();
    }
    actor_update_input(&actor_identity[0]);
    actor_update_input(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_update_input(&actor_identity[2]);
    actor_update_button_latches(&actor_identity[0]);
    actor_update_button_latches(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_update_button_latches(&actor_identity[2]);
    frame0 = actor_motion.playback[0].frame;
    frame1 = actor_motion.playback[1].frame;
    mode = match_control.session.mode;
    actor_motion.playback[0].prev_frame = ((uint16)frame0);
    actor_motion.playback[1].prev_frame = ((uint16)frame1);
    if (mode == 8)
    {
        val = actor_motion.playback[2].frame;
        actor_motion.playback[2].prev_frame = ((uint16)val);
    }
    actor_update_reaction_transitions(0x800AAAB4);
    val = round_state.sim_tick;
    mode = match_control.session.mode;
    round_state.prev_sim_tick = (val);
    if (mode == 8 && force_update())
        round_state.phase = (7);
finish:
    if (!frame_clock.catch_up_frame)
        frame_clock.rebuild_scene = FRAME_REBUILD_MATCH;
    if (match_control.session.mode == 5)
        round_state.training_pause_result = (training_update());
    return (sint16)round_state.phase;
}

uint32 match_update(void)
{
    UI_PACKET_BANK packet_bank;
    const UI_PACKET_BANK *saved_bank;
    uint32 prev, idx, val, first, second, mode, state;
    ROUND_SNAPSHOT saved;
    uint32 character0, enabled0, variant0, character1, enabled1, variant1;
    FUNCTION_MARKER(0x80050428, "SLUS_004.02");
    if (game_flow_poll_frontend_reset())
        return 1;
    idx = frame_clock.draw_bank;
    prev = work_memory.packet_cursor;
    saved_bank = work_memory.ui_packet_bank;
    val = work_memory.draw_banks[idx].shared.address;
    state = (sint16)game_flow.phase;
    if (state >= 3 && state <= 7)
        frame_clock.retained_ui_y = FRAME_RETAIN_UI_FULL;
    packet_bank.size = PSX_DRAM_SIZE - (val & (PSX_DRAM_SIZE - 1u));
    packet_bank.words = (uint32 *)work_memory.draw_banks[idx].shared.data;
    work_memory.ui_packet_bank = &packet_bank;
    work_memory.packet_cursor = 0;
    switch (state)
    {
        case 0:
            mode = match_control.session.mode;
            match_control.join_locked = (uint16)(0);
            if (mode == 6)
            {
                pad_set_rumble_enabled(0, 0);
                pad_set_rumble_enabled(1, 0);
                game_flow.phase = (uint16)(1);
                goto initialize_mode;
            }
            pad_set_rumble_enabled(0, game_settings.rumble[0]);
            pad_set_rumble_enabled(1, game_settings.rumble[1]);
            match_control.session.selection_layout = (uint8)(8);
            match_control.session.selection_phase = (uint8)(1);
            if (match_uses_main_selection())
            {
                frame_clock_set_manual(1);
                game_flow.scr = (uint16)(10);
                goto restart;
            }
            resource_schedule_overlay(4);
            resource_transition(9, 0);
            break;
        case 1:
        initialize_mode:
            switch (match_control.session.mode)
            {
                case 0:
                case 3:
                    match_arcade_build_roster(&match_control.session);
                    break;
                case 2:
                    team_init(&match_control.session);
                    break;
                case 7:
                    ball_reset_controls();
                    break;
                case 8:
                    force_init_match(&match_control.session);
                    force_reset_camera_override();
                    break;
                default:
                    break;
            }
            match_control.session.preserve_roster = (uint8)(1);
            game_flow.phase = (uint16)(2);
            movelist_reset();
            goto initialize_players;
        case 2:
        initialize_players:
            first = match_control.human_enabled[0];
            second = match_control.human_enabled[1];
            first = first != 0;
            second = second != 0;
            match_control.session.human_count = (uint8)((uint8)(first + second));
            match_control.session.human_mask = (uint8)((uint8)(first | (second << 1)));
            val = match_control.session.human_mask;
            match_control.input_mask = (uint16)val;
            val = match_control.session.human_mask;
            if (val == 1)
            {
                match_control.session.human_side = (uint8)(0);
                match_control.session.cpu_side = (uint8)(1);
            }
            else if (val == 2)
            {
                match_control.session.human_side = (uint8)(1);
                match_control.session.cpu_side = (uint8)(0);
            }
            else if (val == 0 || val == 3)
            {
                match_control.session.human_side = (uint8)(0);
                match_control.session.cpu_side = (uint8)(0);
            }
            val = match_control.session.progress.data.carry_ticks;
            mode = match_control.session.mode;
            match_control.session.result = (uint8)(0);
            match_control.session.winner = (uint8)(0);
            match_control.session.loser = (uint8)(0);
            match_control.session.progress.data.round_ticks = (uint32)(val);
            switch (mode)
            {
                case 0:
                case 3:
                    match_arcade_prepare_opponent(&match_control.session);
                    break;
                case 2:
                    team_prepare_match(&match_control.session);
                    break;
                case 4:
                    match_prepare_survival_opponent(&match_control.session);
                    break;
                case 7:
                    ball_prepare_match_opponent(&match_control.session);
                    break;
                case 8:
                    force_configure_match(&match_control.session);
                    force_update_camera_override(force_player.human_pad);
                    match_control.session.human_mask = (uint8)(1);
                    match_control.input_mask = (uint16)(1);
                    match_control.session.human_side = (uint8)(0);
                    match_control.session.cpu_side = (uint8)(1);
                    break;
                default:
                    break;
            }
            game_flow.timer = (uint32)(frame_clock.sampled_tick);
            stage_select_for_match(&match_control.session);
            match_control.session.selection_layout = (uint8)(8);
            match_control.session.selection_phase = (uint8)(3);
            game_flow_open_transition();
            break;
        case 3:
            character0 = match_control.sel_character[0];
            enabled0 = match_control.ai_enabled[0];
            variant0 = match_control.sel_costume[0];
            enabled1 = match_control.ai_enabled[1];
            character1 = match_control.sel_character[1];
            variant1 = match_control.sel_costume[1];
            match_prepare_actors(character0, enabled0, variant0, character1, enabled1, variant1);
            game_flow.phase = (uint16)(4);
            goto wait_initialization;
        case 4:
        wait_initialization:
            first = frame_clock.sampled_tick;
            second = game_flow.timer;
            if (first - second >= 60)
                game_flow.phase = (uint16)(5);
            break;
        case 5:
            frame_clock_set_manual(1);
            game_flow.phase = (uint16)(6);
            break;
        case 6:
            frame_clock_set_manual(0);
            game_flow.phase = (uint16)(7);
            break;
        case 7:
            camera_state.finish_transform_active = 0;
            round_begin();
            match_control.hud_enabled = (uint16)((uint16)(match_control.session.mode != 5));
            match_control.join_locked = (uint16)(0);
            match_control.session.challenger_active = (uint8)(0);
            game_flow.timer = (uint32)(8);
            game_flow.phase = (uint16)(8);
            break;
        case 8:
            val = game_flow.timer;
            if (val)
            {
                game_flow.timer = (uint32)(val - 1);
            }
            else if (match_control.session.options.data.join_enabled)
            {
                first = match_accept_challenger(0);
                second = match_accept_challenger(1);
                if (first | second)
                {
                    game_flow.phase = (uint16)(13);
                    break;
                }
            }
            val = match_update_frame();
            mode = match_control.session.mode;
            if (mode == 6 && (sint32)val >= 3)
            {
                game_flow.phase = (uint16)(24);
                break;
            }
            if (val == 7)
            {
                game_flow.phase = (uint16)(21);
                break;
            }
            if ((sint32)val < 9)
                break;
            if (val == 10)
            {
                frame_clock_set_manual(1);
                if (match_control.session.mode == 3)
                    game_flow.phase = (uint16)(19);
                else
                    game_flow.phase = (uint16)(15);
                break;
            }
            if (val == 11)
            {
                game_flow.phase = (uint16)(25);
                break;
            }
            mode = match_control.session.mode;
            if (mode == 5)
            {
                game_flow.phase = (uint16)(0);
                idx = match_control.secondary_player;
                match_control.human_enabled[(idx * 2) >> 1] = (uint16)(0);
                match_control.selection_retained[1] = (uint16)(0);
                match_control.selection_retained[0] = (uint16)(0);
                break;
            }
            if (!match_control.session.result)
            {
                game_flow.phase = (uint16)(5);
                break;
            }
            switch (mode)
            {
                case 0:
                    match_finish_arcade_result(&match_control.session);
                    break;
                case 1:
                    match_finish_versus_result(&match_control.session);
                    break;
                case 2:
                    team_finish_match(&match_control.session);
                    break;
                case 3:
                    match_finish_time_attack_result(&match_control.session);
                    break;
                case 4:
                    match_finish_survival_result(&match_control.session);
                    break;
                case 5:
                case 6:
                    game_flow.phase = (uint16)(24);
                    break;
                case 7:
                    ball_finish_match(&match_control.session);
                    break;
                case 8:
                    force_finish_match(&match_control.session);
                    break;
                default:
                    break;
            }
            break;
        case 9:
            sound_play_common(22);
            music_volume_fade(60, 60);
            match_begin_continue();
            match_control.session.selection_transition = (uint8)(1);
            game_flow.phase = (uint16)(10);
            goto continue_screen;
        case 10:
        continue_screen:
            match_update_frame();
            first = match_control.session.loser;
            second = match_control.session.winner;
            val = match_poll_continue(first);
            if (val == 1 || val == 2)
            {
                game_flow.phase = (uint16)(val == 1 ? 2 : 0);
                first = match_control.session.winner;
                match_control.session.selection_transition = (uint8)(0);
                match_select_primary(first);
            }
            else if (val)
            {
                game_flow.phase = (uint16)(11);
                match_control.session.selection_transition = (uint8)(0);
            }
            break;
        case 11:
            game_flow.timer = (uint32)(0);
            idx = match_control.session.loser;
            match_control.human_enabled[(idx * 2) >> 1] = (uint16)(0);
            sound_play_common(0x1017);
            music_play(3, 0);
            game_flow.phase = (uint16)(12);
            goto game_over;
        case 12:
        game_over:
            text_render_native(match_game_over_format, 1, 2, 85, 200);
            match_update_frame();
            val = game_flow.timer + 1;
            game_flow.timer = (uint32)(val);
            if ((sint32)val >= 121)
                game_flow_open_score_scr();
            break;
        case 13:
            sound_play_effect(0, 0x49A1, 0);
            music_volume_fade(0, 30);
            game_flow.timer = (uint32)(8);
            match_control.session.challenger_active = (uint8)(1);
            if (match_uses_main_selection())
                goto restart_challenger;
            game_flow.phase = (uint16)(14);
            goto challenger;
        case 14:
        challenger:
            val = match_update_frame();
            if ((sint32)val > 0 || (sint32)game_flow.timer >= 24)
                round_state.simulation_hold = (uint32)(1);
            if (game_flow.timer & 24)
                text_render_native(match_challenger_format, 7, 2, 8, 288);
            if (game_flow.timer == 40)
                resource_prepare(4);
            val = game_flow.timer + 1;
            game_flow.timer = (uint32)(val);
            if ((sint32)val < 74)
                break;
        restart_challenger:
            frame_clock_set_manual(1);
            if (match_control.session.options.data.reset_selection_on_join)
            {
                match_control.selection_retained[1] = (uint16)(0);
                match_control.selection_retained[0] = (uint16)(0);
            }
        restart:
            game_flow.phase = (uint16)(0);
            break;
        case 15:
            frame_clock_set_manual(0);
            game_flow.phase = (uint16)(16);
            break;
        case 16:
            match_begin_arcade_scene();
            game_flow.phase = (uint16)(17);
            break;
        case 17:
            if (match_update_arcade_scene())
            {
                game_flow.phase = (uint16)(18);
            }
            else
            {
                idx = match_control.session.human_side;
                if (pad_input.pressed[(idx * 2) >> 1] & 0x800)
                    game_flow.phase = (uint16)(18);
            }
            break;
        case 18:
            frame_clock_set_manual(1);
            game_flow.phase = (uint16)(19);
            break;
        case 19:
            frame_clock_set_manual(0);
            game_flow.phase = (uint16)(20);
            break;
        case 20:
            match_arcade_select_final_boss(match_control.session.variant.arcade.roster);
            match_control.session.result = (uint8)(0);
            match_control.session.winner = (uint8)(0);
            match_control.session.loser = (uint8)(0);
            match_control.session.selection_detail = (uint8)(0);
            match_arcade_prepare_opponent(&match_control.session);
            stage_select_for_match(&match_control.session);
            round_save_snapshot(&saved);
            character0 = match_control.sel_character[0];
            enabled0 = match_control.ai_enabled[0];
            variant0 = match_control.sel_costume[0];
            enabled1 = match_control.ai_enabled[1];
            character1 = match_control.sel_character[1];
            variant1 = match_control.sel_costume[1];
            match_prepare_actors(character0, enabled0, variant0, character1, enabled1, variant1);
            round_restore_snapshot(&saved);
            game_flow.phase = (uint16)(5);
            break;
        case 21:
            frame_clock_set_manual(1);
            game_flow.phase = (uint16)(22);
            break;
        case 22:
            frame_clock_set_manual(0);
            game_flow.phase = (uint16)(23);
            break;
        case 23:
            force_prepare_boss();
            game_flow.phase = (uint16)(8);
            break;
        case 24:
            sound_stop_music_and_voices(0);
            pad_reset_rumble_events();
            if (game_flow_is_cycle_active())
                game_flow_open_score_scr();
            else
                game_flow_start_frontend(3);
            break;
        default:
            sound_stop_music_and_voices(1);
            sound_play_transition_effect();
            pad_reset_rumble_events();
            game_flow_start_frontend(4);
            break;
    }
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = prev;
    return 0x800B0000;
}

uint32 match_select_primary(uint32 side)
{
    FUNCTION_MARKER(0x8005118C, "SLUS_004.02");
    match_control.primary_player = (uint8)side;
    match_control.secondary_player = (uint8)((side + 1) & 1);
    match_control.win_streak = 0;
    return 0x800B0000;
}

uint32 match_rec_win(uint32 side)
{
    uint32 count;
    FUNCTION_MARKER(0x800511B0, "SLUS_004.02");
    if (side == match_control.primary_player)
    {
        count = match_control.win_streak + 1;
    }
    else
    {
        match_control.primary_player = side;
        match_control.secondary_player = (side + 1) & 1;
        count = 1;
    }
    match_control.win_streak = count;
    return count;
}

static uint32 match_select_secondary(uint32 idx)
{
    FUNCTION_MARKER(0x800511F8, "SLUS_004.02");
    match_control.secondary_player = (uint8)idx;
    return 0x800B0000;
}

void match_resolve_round(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 mode, first, second, val, limit, selector;
    const ACTOR_IDENTITY *priority, *other;
    sint32 first_wins, second_wins;
    FUNCTION_MARKER(0x8003E52C, "SLUS_004.02");
    ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    const ACTOR_HEALTH_STATE *health_state = &actor_health[(uint32)(actor - actor_identity)];
    const ACTOR_HEALTH_STATE *opponent_health = &actor_health[(uint32)(opponent - actor_identity)];
    mode = match_control.session.mode;
    if (mode == 8)
    {
        if (combat_actor->ai_enabled)
        {
            second = opponent_health->ratio;
            first = health_state->ratio;
            if (first < second && !(round_state.result_flags & 1))
            {
                combat_opponent->round_result = (uint16)1;
                combat_actor->round_result = (uint16)0xFFFF;
                val = combat_opponent->win_count;
                combat_opponent->win_count = ((uint16)(val + 1));
                goto finish;
            }
            combat_opponent->round_result = (uint16)0xFFFF;
            val = combat_actor->win_count;
            combat_actor->round_result = (uint16)1;
            combat_actor->win_count = ((uint16)(val + 1));
            goto finish;
        }
        first = health_state->ratio;
        second = opponent_health->ratio;
        if (second < first && !(round_state.result_flags & 1))
            goto first_winner;
        goto second_winner;
    }
    first = health_state->ratio;
    second = opponent_health->ratio;
    if (second < first)
        goto first_winner;
    if (first < second)
        goto second_winner;
    val = round_state.round_cap;
    first_wins = (sint16)combat_actor->win_count;
    second_wins = (sint16)combat_opponent->win_count;
    round_state.round_cap = ((uint16)(val - 1));
    priority = actor;
    other = opponent;
    if (first_wins < second_wins)
    {
        priority = opponent;
        other = actor;
    }
    else if (first_wins == second_wins)
    {
        selector = match_control.input_mask;
        val = selector == 1;
        if (selector == 3)
            val = match_control.primary_player;
        if (val)
        {
            priority = opponent;
            other = actor;
        }
    }
    val = actor_combat[(uint32)(priority - actor_identity)].win_count;
    actor_combat[(uint32)(priority - actor_identity)].win_count = ((uint16)(val + 1));
    val = actor_combat[(uint32)(other - actor_identity)].win_count;
    actor_combat[(uint32)(other - actor_identity)].win_count = ((uint16)(val + 1));
    actor_combat[(uint32)(priority - actor_identity)].round_result = (uint16)0xFFFF;
    actor_combat[(uint32)(other - actor_identity)].round_result = (uint16)0xFFFF;
    if (match_control.session.options.data.draw_winner_policy)
    {
        first_wins = (sint16)actor_combat[(uint32)(priority - actor_identity)].win_count;
        limit = round_state.wins_required;
        if (first_wins >= (sint32)limit && (sint16)actor_combat[(uint32)(other - actor_identity)].win_count < (sint32)limit)
            actor_combat[(uint32)(priority - actor_identity)].round_result = (uint16)1;
    }
    else
    {
        first_wins = (sint16)actor_combat[(uint32)(priority - actor_identity)].win_count;
        limit = round_state.wins_required;
        if (first_wins >= (sint32)limit)
            actor_combat[(uint32)(priority - actor_identity)].round_result = (uint16)1;
        second_wins = (sint16)actor_combat[(uint32)(other - actor_identity)].win_count;
        limit = round_state.wins_required;
        val = actor_combat[(uint32)(other - actor_identity)].win_count;
        if (second_wins >= (sint32)limit)
            actor_combat[(uint32)(other - actor_identity)].win_count = ((uint16)(val - 1));
    }
    goto finish;
first_winner:
    combat_actor->round_result = (uint16)1;
    combat_opponent->round_result = (uint16)0xFFFF;
    val = combat_actor->win_count;
    combat_actor->win_count = ((uint16)(val + 1));
    goto finish;
second_winner:
    combat_actor->round_result = (uint16)0xFFFF;
    val = combat_opponent->win_count;
    combat_opponent->round_result = (uint16)1;
    combat_opponent->win_count = ((uint16)(val + 1));
finish:
    limit = round_state.round_cap;
    val = round_state.number;
    if ((sint32)val >= (sint32)limit)
    {
        match_publish_result(actor, opponent);
        return;
    }
    first_wins = (sint16)combat_actor->win_count;
    limit = round_state.wins_required;
    if (first_wins >= (sint32)limit)
    {
        match_publish_result(actor, opponent);
        return;
    }
    second_wins = (sint16)combat_opponent->win_count;
    if (second_wins >= (sint32)limit)
    {
        match_publish_result(actor, opponent);
        return;
    }
    return;
}

static void match_publish_result(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    sint32 first, second;
    uint32 kind, winner, alternate, selector;
    FUNCTION_MARKER(0x8003E800, "SLUS_004.02");
    const ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    first = (sint16)combat_actor->win_count;
    second = (sint16)combat_opponent->win_count;
    if (second < first)
    {
        kind = 1;
        winner = 0;
        alternate = 1;
    }
    else if (first < second)
    {
        kind = 2;
        winner = 1;
        alternate = 0;
    }
    else
    {
        selector = match_control.input_mask;
        winner = selector == 1;
        if (selector == 3)
            winner = match_control.primary_player;
        alternate = (winner + 1) & 1;
        kind = 3;
    }
    match_control.session.result = ((uint8)kind);
    match_control.session.winner = ((uint8)winner);
    match_control.session.loser = ((uint8)alternate);
    return;
}

static uint32 match_build_ladder(MATCH_LADDER_ENTRY *dst, uint32 packed_selection)
{
    uint8 pool[22];
    uint32 alternate;
    uint32 boss;
    uint32 player;
    uint32 mask;
    uint32 first_mask;
    uint32 count;
    uint32 idx;
    uint32 row;
    uint32 random;
    uint32 choice;
    uint32 last;
    uint32 character;

    FUNCTION_MARKER(0x800B1FCC, "SLUS_004.02-BNS-logical-00");
    alternate = (packed_selection & 3) != 0;
    boss = 13;
    player = ((sint32)packed_selection >> 2);
    if (player == 13)
        boss = 9;
    mask = game_settings.character_unlocks;
    if (match_control.session.mode == 3)
    {
        mask &= 0x157FFF;
    }
    else
    {
        mask &= 0x1FFFFF;
        if (game_settings.unlock_initialized)
            mask |= 0x20000;
    }
    mask &= 0xFFEF9FFF;
    mask &= ~(1u << (player & 31));
    mask &= ~(1 << boss);
    first_mask = mask & 0x3FF;
    count = 0;
    for (idx = 0; idx < 22; ++idx)
    {
        if (first_mask & (1 << idx))
            pool[count++] = idx;
    }
    match_control.roster_pool_count = count;
    for (row = 0; row < 4; ++row)
    {
        random = random_next_effect();
        count = match_control.roster_pool_count;
        choice = random % count;
        --count;
        match_control.roster_pool_count = count;
        last = pool[count];
        character = pool[choice];
        pool[choice] = last;
        mask &= ~(1 << (character & 31));
        dst[row].character = (uint8)character;
    }
    count = 0;
    for (idx = 0; idx < 22; ++idx)
    {
        if (mask & (1 << idx))
            pool[count++] = idx;
    }
    match_control.roster_pool_count = count;
    for (; row < 8; ++row)
    {
        random = random_next_effect();
        count = match_control.roster_pool_count;
        choice = random % count;
        --count;
        match_control.roster_pool_count = count;
        last = pool[count];
        character = pool[choice];
        pool[choice] = last;
        dst[row].character = (uint8)character;
    }
    dst[8].character = (uint8)boss;
    dst[9].character = (uint8)14;
    for (row = 0; row < 10; ++row)
    {
        dst[row].difficulty = (uint8)row;
        character = dst[row].character;
        dst[row].costume = (uint8)(character == 20 || character == 14 ? 0 : alternate);
    }
    return 0;
}

static void match_choose_survival_opponent(MATCH_SESSION *state)
{
    GAME_VALUE_PAIR pairs[22];
    uint32 mask;
    uint32 prev;
    uint32 count;
    uint32 idx;
    uint32 threshold;
    uint32 eligible;
    uint32 random;
    uint32 next;
    uint32 flags;
    uint32 sel;
    uint32 *dst;
    sint32 round;
    FUNCTION_MARKER(0x800B26D0, "SLUS_004.02-BNS-logical-00");
    round = (state->progress.data.battle_idx);
    mask = round < 7 ? 0x3FF : round < 17 ? 0xFBFFF : 0x1FFFFF;
    mask &= 0x157FFF;
    for (idx = 0; idx < 4; ++idx)
    {
        prev = state->variant.result.recent_character[idx];
        if (prev != 22)
            mask &= ~((uint32)1 << (prev & 31));
    }
    count = 0;
    for (idx = 0; idx < 22; ++idx)
    {
        if (mask & ((uint32)1 << idx))
        {
            pairs[count].key = idx;
            pairs[count].val = state->variant.result.defeat_count[idx];
            ++count;
        }
    }
    game_sort_val_pairs(pairs, count, 1);
    prev = state->variant.result.stage_key.word;
    threshold = pairs[0].val;
    if (prev >= 20)
        threshold += 4;
    eligible = 0;
    while (eligible < count && pairs[eligible].val <= threshold)
        ++eligible;
    random = random_next_effect();
    next = state->variant.result.recent_idx.word + 1;
    flags = frame_clock.sampled_tick;
    sel = pairs[(random % eligible)].key;
    state->variant.result.opponent.word = ((sel << 2) + (flags & 1));
    if ((sint32)next >= 4)
        next = 0;
    dst = &state->variant.result.recent_character[next];
    state->variant.result.recent_idx.word = (next);
    *dst = sel;
    return;
}

uint32 match_selection_status(uint32 player)
{
    uint32 sel;
    uint32 active;

    FUNCTION_MARKER(0x80051114, "SLUS_004.02");
    sel = match_control.human_enabled[(player * 2) >> 1];
    active = match_control.selection_retained[(player * 2) >> 1];
    return ((sel != 0) << 1) | (active != 0);
}

uint32 match_resolve_duplicate_costumes(MATCH_COSTUME_INPUT *input)
{
    MATCH_COSTUME_CHOICE *first;
    MATCH_COSTUME_CHOICE *second;
    uint32 result;
    uint32 left;
    uint32 val;
    FUNCTION_MARKER(0x8004F04C, "SLUS_004.02");
    first = input->choice[0];
    second = input->choice[1];
    result = second->enabled;
    if (!result)
        return result;
    left = first->character;
    result = second->character;
    if (left != result)
        return result;
    left = first->costume;
    result = second->costume;
    if (left != result)
        return result;
    result = second->priority;
    if (!result)
    {
        result = first->priority;
        if (result)
        {
            result = left ^ 1;
            second->costume = (sint32)left < 2 ? result : 0;
            return result;
        }
    }
    val = second->costume;
    result = val ^ 1;
    first->costume = (sint32)val < 2 ? result : 0;
    return result;
}

static void match_begin_arcade_scene(void)
{
    WORK_ORDERING_TABLE *owner_header;
    uint32 reset_pos;
    uint32 actor;
    uint32 other;
    uint32 alternate;
    uint32 model_slot;
    uint32 stage;
    uint32 other_identity;
    ACTOR_MODEL_RESOURCE_SOURCE model;
    ACTOR_AUX_RESOURCE_SOURCE packets;
    uint32 row;
    MATCH_ARCADE_ACTOR *slot;
    TILE *tile;
    uint32 *ordering;
    uint32 first_angle;
    uint32 second_angle;
    sint32 packed;
    sint32 packed_again;

    FUNCTION_MARKER(0x800B3CA0, "SLUS_004.02-BNS-logical-00");
    match_arcade_scene.phase = 0;
    match_arcade_scene.pause_flags = 0;
    match_arcade_scene.fade_enabled = 0;
    match_arcade_scene.hide_objects = 0;
    stage_scene_init_background(6);
    match_control.session.selection_detail = (uint8)1;
    sound_stop_unreserved_voices(0);
    actor_pose_reset_blend(&actor_identity[0]);
    actor_pose_reset_blend(&actor_identity[1]);
    /* The final muted voice leaves the first reset selector zero */
    actor_reset_round(&actor_identity[0], &actor_identity[1], 0);
    /* Recover the pure texture selector retained by the preceding reset */
    reset_pos = actor_render_default_tex_selector(&actor_identity[0]) & 255;
    actor_reset_round(&actor_identity[1], &actor_identity[0], reset_pos);
    sound_prepare_actor_banks();
    for (row = 0; row < 2; ++row)
    {
        slot = &match_arcade_scene.actors[row];
        slot->active = 0;
        slot->frame = 0;
        slot->animation = 0;
    }
    row = match_control.session.human_mask & 1;
    alternate = match_control.session.variant.arcade.roster[8].costume;
    if (row)
    {
        match_arcade_scene.script = match_arcade_script_first;
        actor = 0;
        other = 1;
    }
    else
    {
        match_arcade_scene.script = match_arcade_script_second;
        actor = 1;
        other = 0;
    }
    ACTOR_IDENTITY *model_actor = &actor_identity[actor];
    if ((sint16)model_actor->character == 13)
        model_slot = alternate ? 19 : 18;
    else
        model_slot = alternate ? 27 : 26;
    actor_set_model(model_actor, model_slot);
    packed = (sint16)model_actor->variant_key;
    if (packed < 0)
        packed += 3;
    packed_again = (sint16)model_actor->variant_key;
    model_actor->motion_character = ((uint16)(packed >> 2));
    if (packed_again < 0)
        packed_again += 3;
    model_actor->character = ((uint16)(packed_again >> 2));
    stage = stage_selection.stage;
    model_slot = (sint16)actor_identity[0].model;
    other_identity = other;
    resource_cache_set_requested(stage, model_slot, model_slot);
    actor_load_resources(&actor_identity[actor], &model, &packets);
    actor_setup_noop();
    actor_render_init(&actor_identity[actor], model.recs, packets.resource);
    model = actor_render_get_model_src(other_identity);
    packets = actor_render_get_auxiliary_src(other_identity);
    actor_render_init(&actor_identity[other], model.recs, packets.resource);
    resource_cache_changed(1, 1);
    resource_cache_changed(2, 1);
    actor_transform[0].angle[1] = (uint16)0x4000;
    actor_transform[1].angle[1] = (uint16)0x4000;
    first_angle = actor_transform[0].angle[1];
    second_angle = actor_transform[1].angle[1];
    actor_transform[0].angle[0] = (uint16)0;
    actor_transform[0].pos[0] = (0);
    actor_transform[0].pos[1] = (0);
    actor_transform[0].angle[2] = (uint16)0;
    actor_transform[0].pos[2] = (0);
    actor_transform[1].angle[0] = (uint16)0;
    actor_transform[1].pos[0] = (0);
    actor_transform[1].pos[1] = (0);
    actor_transform[1].angle[2] = (uint16)0;
    actor_transform[1].pos[2] = (0);
    actor_transform[0].facing[0].heading = ((uint16)first_angle);
    actor_transform[1].facing[0].heading = ((uint16)second_angle);
    if (!gpu_register_packet_range(match_arcade_tiles, sizeof(match_arcade_tiles)))
        abort();
    for (row = 0; row < 2; ++row)
    {
        tile = &match_arcade_tiles[row];
        setTile(tile);
        setRGB0(tile, 0, 0, 0);
        tile->p[0].x = 0;
        tile->p[0].y = 0;
        tile->w = 368;
        tile->h = 480;
    }
    if (!frame_clock.catch_up_frame)
    {
        row = frame_clock.draw_bank;
        owner_header = work_memory.ordering_table;
        ordering = graphics_game_ordering_tail(owner_header);
        tile = &match_arcade_tiles[row];
        AddPrim(ordering, tile);
    }
}

static uint32 match_update_arcade_scene(void)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    ACTOR_ANIMATION_RECORD *animation_rec;
    WORK_ORDERING_TABLE *owner_header;
    uint32 *ordering;
    uint32 phase, suppressed, packet, result, camera;
    TILE *tile;
    const MATCH_ARCADE_COMMAND *script;
    MATCH_ARCADE_ACTOR *slot;
    uint32 actor, idx, flags, saved, paused;
    uint32 val, frame, last, level, step;
    sint32 time, ticks, opcode, prev, active, end;
    FUNCTION_MARKER(0x800B4060, "SLUS_004.02-BNS-logical-00");
    phase = match_arcade_scene.phase;
    if (!phase)
    {
        camera_reset();
        camera_init_view_cycle(&actor_identity[0], &actor_identity[1]);
        camera_init_views(&actor_identity[0], &actor_identity[1]);
        /* The preceding camera reset returns with its side carrier zero */
        camera_update_sequence(2, 0, 0);
        match_arcade_scene.camera_ready = 0;
        tile = &match_arcade_tiles[frame_clock.draw_bank];
        tile->w = 368;
        suppressed = frame_clock.catch_up_frame;
        tile->h = 480;
        if (!suppressed)
        {
            owner_header = work_memory.ordering_table;
            ordering = graphics_game_ordering_tail(owner_header);
            AddPrim(ordering, tile);
        }
        phase = match_arcade_scene.phase;
        match_arcade_scene.ticks = 0;
        match_arcade_scene.phase = phase + 1;
        return 0;
    }
    if (phase == 2)
    {
        ordering = graphics_ui_ordering_entry(0);
        packet = work_memory.packet_cursor;
        result = scr_append_fade(ordering + 7, packet, 512);
        camera = match_arcade_scene.camera_ready;
        work_memory.packet_cursor = result;
        if (!camera)
            match_arcade_scene.camera_ready = camera_update_sequence(0, 0, 0);
        else
            camera_update(&actor_identity[0], &actor_identity[1], &round_state.presentation_phase, 1);
        val = match_arcade_scene.ticks - 1;
        match_arcade_scene.ticks = val;
        return (sint32)val < 0;
    }
    if (phase != 1)
        return 1;
    if ((sint32)match_arcade_scene.ticks >= 5)
    {
        tile = &match_arcade_tiles[frame_clock.draw_bank];
        tile->w = 368;
        tile->h = 100;
    }
    script = match_arcade_scene.script;
    time = script->tick;
    ticks = match_arcade_scene.ticks;
    if (ticks >= time)
    {
        for (;;)
        {
            script = match_arcade_scene.script;
            opcode = script->opcode;
            if (opcode == -1)
            {
                phase = match_arcade_scene.phase;
                match_arcade_scene.ticks = 2;
                match_arcade_scene.phase = phase + 1;
                break;
            }
            switch (opcode)
            {
                case 2:
                case 3:
                    slot = &match_arcade_scene.actors[opcode == 2 ? 0 : 1];
                    actor = opcode == 2 ? 0 : 1;
                    prev = (sint16)slot->animation;
                    val = (sint16)script->argument;
                    if (prev != (sint32)val)
                    {
                        lookup_reference = actor_get_animation(&actor_identity[actor], val);
                        actor_motion.playback[actor].animation = lookup_reference;
                        actor_motion.playback[actor].pose_animation = lookup_reference;
                    }
                    script = match_arcade_scene.script;
                    slot->animation = script->argument;
                    slot->frame = script->first_frame;
                    val = script->last_frame;
                    slot->active = 1;
                    slot->last_frame = val;
                    break;
                case 5:
                    val = (sint16)script->argument;
                    match_arcade_scene.fade_level = 0;
                    match_arcade_scene.fade_enabled = 1;
                    match_arcade_scene.fade_step = val;
                    break;
                case 6:
                    music_play(5, 0);
                    break;
                default:
                    break;
            }
            script = match_arcade_scene.script;
            ticks = match_arcade_scene.ticks;
            time = (script + 1)->tick;
            match_arcade_scene.script = script + 1;
            if (ticks < time)
                break;
        }
    }
    for (idx = 0; idx < 2; ++idx)
    {
        slot = &match_arcade_scene.actors[idx];
        actor = idx;
        active = (sint16)slot->active;
        if (active == 1)
        {
            frame = slot->frame;
            animation_rec = actor_motion_animation_rec(&actor_motion.playback[actor].animation);
            ++frame;
            actor_motion.playback[actor].frame = (uint16)frame;
            actor_motion.playback[actor].pose_frame = (uint16)frame;
            flags = animation_record_field(animation_rec, flags);
            saved = flags & 0x40000000;
            animation_record_field(animation_rec, flags) = flags & 0xBFFFFFFF;
            /* Both original iterations update the fixed first actor here */
            actor_update_animation_events(&actor_identity[0]);
            actor_pose_decode_workspace.skip_blend_once = active;
            actor_render_update_frame(&actor_identity[actor], (actor ? REPLAY_TRACK_OTHER : REPLAY_TRACK_FIRST));
            animation_rec = actor_motion_animation_rec(&actor_motion.playback[actor].animation);
            paused = match_arcade_scene.pause_flags;
            flags = animation_record_field(animation_rec, flags);
            animation_record_field(animation_rec, flags) = (flags & 0xBFFFFFFF) | saved;
            if (!(paused & 1))
                slot->frame = slot->frame + 1;
            frame = (sint16)slot->frame;
            end = (sint16)slot->last_frame;
            last = slot->last_frame;
            if (end < (sint32)frame)
                slot->frame = last;
        }
    }
    if (match_arcade_scene.camera_ready)
        camera_update(&actor_identity[0], &actor_identity[1], &round_state.presentation_phase, 0x800AC340);
    else if (!(match_arcade_scene.pause_flags & 1))
        match_arcade_scene.camera_ready = camera_update_sequence(0, 0, 0);
    stage_scene_draw_frame(&actor_identity[0], &actor_identity[1]);
    if (!match_arcade_scene.hide_objects)
    {
        stage_scene_draw_objects();
        if (!frame_clock.catch_up_frame)
        {
            idx = frame_clock.draw_bank;
            owner_header = work_memory.ordering_table;
            ordering = graphics_game_ordering_tail(owner_header);
            tile = &match_arcade_tiles[idx];
            AddPrim(ordering, tile);
        }
    }
    else
    {
        stage_scene_draw_background(frame_clock.draw_bank);
    }
    actor_render_select_light_color(stage_selection.stage);
    actor_contact_update_body_radii(&actor_identity[0]);
    actor_render_advance_light_pulse();
    camera_publish_render_matrices();
    actor_render_advance_dither();
    if (match_arcade_scene.fade_enabled)
    {
        level = match_arcade_scene.fade_level;
        if ((sint32)level >= 208)
            match_arcade_scene.hide_objects = 1;
        if ((sint32)level >= 257)
            match_arcade_scene.fade_level = 256;
        packet = work_memory.packet_cursor;
        ordering = graphics_ui_ordering_entry(0);
        level = match_arcade_scene.fade_level;
        result = scr_append_fade(ordering + 2, packet, (level + 256));
        paused = match_arcade_scene.pause_flags;
        work_memory.packet_cursor = result;
        if (!(paused & 1))
        {
            level = match_arcade_scene.fade_level;
            step = match_arcade_scene.fade_step;
            match_arcade_scene.fade_level = level + step;
        }
    }
    match_arcade_scene.ticks = match_arcade_scene.ticks + 1;
    return 0;
}

static uint32 match_begin_continue(void)
{
    FUNCTION_MARKER(0x8004FFE0, "SLUS_004.02");
    game_flow.timer = (808);
    return 808;
}

static uint32 match_poll_continue(uint32 side)
{
    uint32 offset, buttons, val, numerator, quotient, remainder;
    FUNCTION_MARKER(0x8004FFF0, "SLUS_004.02");
    offset = side * 2;
    buttons = pad_input.pressed[(offset) >> 1];
    if (buttons & 0x800)
    {
        match_control.human_enabled[(offset) >> 1] = (uint16)(1);
        sound_play_transition_effect();
        if (match_control.session.options.data.selection.data.change_character == 0)
        {
            match_control.selection_retained[(offset) >> 1] = (uint16)(1);
            return 1;
        }
        match_control.selection_retained[(offset) >> 1] = (uint16)(0);
        return 2;
    }
    if (buttons & 0xF0)
    {
        val = game_flow.timer;
        game_flow.timer = (uint32)((sint32)val < 90 ? 0 : val - 90);
    }
    val = game_flow.timer;
    if (val == 0)
        return 0xFFFFFFFF;
    if ((sint32)val > 0)
        game_flow.timer = (uint32)(val - 1);
    numerator = game_flow.timer + 90;
    quotient = ((sint32)numerator / 90);
    remainder = numerator - quotient * 90;
    if (quotient < 9 && remainder == 89)
        sound_play_common(quotient ? quotient + 0x1004 : 0x1017);
    text_render_native(match_continue_format, 9, 2, 63, 200, quotient);
    return 0;
}

uint32 match_accept_challenger(uint32 idx)
{
    uint32 offset = idx * 2;
    uint32 flags;
    FUNCTION_MARKER(0x80050F5C, "SLUS_004.02");
    if (!(pad_input.pressed[offset >> 1] & 0x800))
        return 0;
    if (match_control.join_locked)
        return 0;
    if (match_control.human_enabled[offset >> 1])
        return 0;
    flags = pad_input.held[offset >> 1];
    if (flags & 0x800)
        match_control.session.options.data.selection.data.modifier = (uint8)(flags == 0x80C);
    match_control.human_enabled[offset >> 1] = (uint16)1;
    match_control.selection_retained[offset >> 1] = (uint16)0;
    match_select_secondary(idx);
    return 1;
}

uint32 match_reconcile_costumes(uint32 pad)
{
    uint32 selection[2][4];
    uint32 other = (pad + 1) & 1;
    uint32 offset = pad * 2;
    uint32 other_offset = other * 2;
    FUNCTION_MARKER(0x8004F0E4, "SLUS_004.02");
    selection[pad][0] = match_control.sel_character[offset >> 1];
    selection[pad][1] = match_control.sel_costume[offset >> 1];
    selection[pad][2] = match_control.selection_retained[offset >> 1];
    selection[pad][3] = match_control.human_enabled[offset >> 1];
    selection[other][0] = match_control.sel_character[other_offset >> 1];
    selection[other][1] = match_control.sel_costume[other_offset >> 1];
    selection[other][2] = match_control.selection_retained[other_offset >> 1];
    selection[other][3] = match_control.human_enabled[other_offset >> 1];
    if (selection[other][2] && selection[pad][0] == selection[other][0] && selection[pad][1] == selection[other][1])
    {
        if (!selection[other][3] && selection[pad][3])
        {
            uint32 variant = selection[pad][1];
            selection[other][1] = variant < 2 ? variant ^ 1 : 0;
        }
        else
        {
            uint32 variant = selection[other][1];
            selection[pad][1] = variant < 2 ? variant ^ 1 : 0;
        }
    }
    match_control.sel_character[(offset) >> 1] = ((uint16)selection[pad][0]);
    match_control.sel_costume[(offset) >> 1] = ((uint16)selection[pad][1]);
    match_control.selection_retained[offset >> 1] = (uint16)1;
    match_control.sel_character[(other_offset) >> 1] = ((uint16)selection[other][0]);
    match_control.sel_costume[(other_offset) >> 1] = ((uint16)selection[other][1]);
    return 0x800ADD98 + other_offset;
}

static uint32 match_prepare_actors(uint32 character0, uint32 enabled0, uint32 variant0, uint32 character1, uint32 enabled1, uint32 variant1)
{
    uint32 entry_mode;
    uint32 difficulty;
    uint32 archive;
    uint32 result;
    const ACTOR_IDENTITY *health_actor;
    uint32 n_first;
    uint32 n_second;
    uint32 sel_character;
    uint32 sel_variant;
    uint32 last_slot;
    uint32 last_character;
    uint32 last_variant;
    ACTOR_MODEL_RESOURCE_SOURCE model0;
    ACTOR_AUX_RESOURCE_SOURCE packets0;
    ACTOR_MODEL_RESOURCE_SOURCE model1;
    ACTOR_AUX_RESOURCE_SOURCE packets1;
    ACTOR_MODEL_RESOURCE_SOURCE model2;
    ACTOR_AUX_RESOURCE_SOURCE packets2;
    uint32 variant;

    FUNCTION_MARKER(0x8002A40C, "SLUS_004.02");
    enabled0 &= 0xFFFF;
    enabled1 &= 0xFFFF;
    frame_clock_adjust_draw_hold(1);
    entry_mode = match_control.session.mode;
    round_state.number = (0);
    difficulty = match_control.session.round_limit + 1;
    round_state.wins_required = ((uint16)difficulty);
    if (difficulty >= 6)
        round_state.wins_required = (uint16)5;
    round_state.round_cap = ((uint16)(round_state.wins_required * 2 - 1));
    if (entry_mode == 8)
    {
        if (!match_control.ai_enabled[0])
        {
            sel_character = (sint32)(sint16)character0;
            sel_variant = (sint32)(sint16)variant0;
        }
        else
        {
            sel_character = (sint32)(sint16)character1;
            sel_variant = (sint32)(sint16)variant1;
        }
        match_control.ai_enabled[0] = 0;
        enabled0 = 0;
        match_control.ai_enabled[1] = 1;
        actor_set_character(&actor_identity[0], sel_character, sel_variant);
        enabled1 = 1;
        if (match_control.session.progress.data.battle_idx < 4)
        {
            variant = force_enemy_costume(stage_selection.stage - 15, 0);
            actor_set_character(&actor_identity[1], 21, variant);
            last_variant = force_enemy_costume(stage_selection.stage - 15, 1);
        }
        else
        {
            actor_set_character(&actor_identity[1], 19, 0);
            last_variant = 0;
        }
        last_slot = 2;
        last_character = 21;
    }
    else
    {
        actor_set_character(&actor_identity[0], ((sint32)(sint16)character0), (uint32)(sint32)(sint16)variant0);
        last_slot = 1;
        last_character = (sint32)(sint16)character1;
        last_variant = (sint32)(sint16)variant1;
    }
    actor_set_character(&actor_identity[last_slot], last_character, last_variant);
    match_update_special_selection_status();
    n_first = actor_normalize_motion_character(((sint16)actor_identity[0].motion_character));
    n_second = (sint16)actor_identity[1].motion_character;
    actor_identity[0].motion_character = ((uint16)n_first);
    n_second = actor_normalize_motion_character(n_second);
    actor_identity[1].motion_character = ((uint16)n_second);
    if (match_control.session.mode == 8)
    {
        result = actor_normalize_motion_character(((sint16)actor_identity[2].motion_character));
        actor_identity[2].motion_character = ((uint16)result);
    }
    archive = actor_motion_prepare(0);
    actor_combat[0].ai_enabled = (uint8)(enabled0 != 0);
    actor_combat[1].ai_enabled = (uint8)(enabled1 != 0);
    if (match_control.session.mode == 8)
        actor_combat[2].ai_enabled = (uint8)1;
    resource_cache_set_requested(stage_selection.stage, ((sint16)actor_identity[0].model), (uint32)(sint16)actor_identity[1].model);
    stage_scene_load_resources(archive);
    particles_init(&actor_identity[0], &actor_identity[1]);
    effects_init_tex_state();
    sound_stop_unreserved_voices(1);
    sound_prepare_actor_banks();
    camera_init_stage_shear(stage_selection.stage);
    work_memory_bind_actor_models();
    actor_motion_load_pending();
    actor_motion_bind_characters();
    actor_load_resources(&actor_identity[0], &model0, &packets0);
    actor_load_resources(&actor_identity[1], &model1, &packets1);
    if (match_control.session.mode == 8 && !force_script.boss_stage)
        actor_load_resources(&actor_identity[2], &model2, &packets2);
    actor_setup_noop();
    actor_setup_noop();
    if (match_control.session.mode == 8 && !force_script.boss_stage)
        actor_setup_noop();
    actor_render_init(&actor_identity[0], model0.recs, packets0.resource);
    actor_render_init(&actor_identity[1], model1.recs, packets1.resource);
    if (match_control.session.mode == 8 && !force_script.boss_stage)
        actor_render_init(&actor_identity[2], model2.recs, packets2.resource);
    resource_cache_changed(1, 1);
    resource_cache_changed(2, 1);
    if (match_control.session.mode == 8)
        force_init_portraits(0, sel_character, sel_variant);
    else
        hud_prepare_portraits(((sint32)(sint16)character0), (uint32)(sint32)(sint16)variant0, (uint32)(sint32)(sint16)character1, (uint32)(sint32)(sint16)variant1);
    hud_update_streak();
    if (match_control.session.mode == 8)
    {
        health_actor = force_primary_actor();
    }
    else
    {
        actor_health_set_max(&actor_identity[0]);
        actor_health_set_max(&actor_identity[1]);
        if (match_control.session.mode != 7)
            goto clear_results;
        health_actor = &actor_identity[2];
    }
    actor_health_set_max(health_actor);

clear_results:
    actor_combat[0].win_count = (uint16)0;
    actor_combat[1].win_count = (uint16)0;
    if (match_control.session.mode == 8)
        actor_combat[2].win_count = (uint16)0;
    replay_reset_control(1);
    actor_render_init_lighting(stage_selection.stage);
    return frame_clock_adjust_draw_hold(0);
}

uint32 match_pressed_buttons(void)
{
    uint32 mode, first, second;
    FUNCTION_MARKER(0x8002B9D4, "SLUS_004.02");
    if (match_control.session.mode == 8)
        return force_player.human_pad ? pad_input.pressed[1] : pad_input.pressed[0];
    mode = match_control.input_mask;
    if (mode == 1)
        return pad_input.pressed[0];
    if (mode == 2)
        return pad_input.pressed[1];
    if (mode == 3)
    {
        first = pad_input.pressed[0];
        second = pad_input.pressed[1];
        return first | second;
    }
    return 0;
}

static void match_rec_stage_result(uint32 row, uint32 character, uint32 costume, uint32 side, uint32 elapsed)
{
    MATCH_STAGE_RESULT *entry = &match_control.session.variant.stage_result.row[row];
    FUNCTION_MARKER(0x8005138C, "SLUS_004.02");
    entry->side = (uint16)(side);
    entry->character = (uint8)(character);
    entry->costume = (uint8)(costume);
    entry->ticks = (uint32)(elapsed);
}

static void match_finish_arcade_result(MATCH_SESSION *state)
{
    uint32 type;
    uint32 winner;
    uint32 other;
    uint32 total;
    uint32 elapsed;
    uint32 character;
    uint32 costume;
    uint32 row;
    FUNCTION_MARKER(0x800B0E84, "SLUS_004.02-BNS-logical-00");
    type = state->human_count;
    if (type == 1)
    {
        winner = state->winner;
        other = state->human_side;
        if (winner == other)
        {
            total = state->progress.data.total_ticks;
            elapsed = state->progress.data.round_ticks;
            winner = state->winner;
            state->progress.data.carry_ticks = (0);
            state->progress.data.total_ticks = (total + elapsed);
            elapsed = state->progress.data.round_ticks;
            character = match_control.sel_character[(winner * 2) >> 1];
            costume = match_control.sel_costume[(winner * 2) >> 1];
            row = state->progress.data.battle_idx;
            match_rec_stage_result(row, character, costume, winner, elapsed);
            other = state->cpu_side;
            character = match_control.sel_character[(other * 2) >> 1];
            game_settings_rec_character17_unlock(character);
            row = state->progress.data.battle_idx + 1;
            state->progress.data.battle_idx = (row);
            if (row < 10)
            {
                game_flow.phase = (uint16)2;
                return;
            }
            winner = state->winner;
            costume = match_control.sel_costume[(winner * 2) >> 1];
            character = match_control.sel_character[(winner * 2) >> 1];
            state->variant.result.player[0].word = (winner);
            state->variant.result.player[1].word = (character * 4 + costume);
            character = match_control.sel_character[(winner * 2) >> 1];
            costume = match_control.sel_costume[(winner * 2) >> 1];
            game_settings_rec_arcade_ending(character, costume);
            winner = state->winner;
            character = match_control.sel_character[(winner * 2) >> 1];
            score_rec_played(character);
            winner = state->winner;
            match_control.hud_enabled = (uint16)0;
            match_control.human_enabled[(winner * 2) >> 1] = (uint16)0;
            game_flow_open_extra(19);
        }
        else
        {
            elapsed = state->progress.data.round_ticks;
            state->progress.data.carry_ticks = (elapsed);
            other = state->loser;
            match_control.human_enabled[(other * 2) >> 1] = (uint16)0;
            other = state->loser;
            match_control.selection_retained[(other * 2) >> 1] = (uint16)0;
            other = state->loser;
            character = match_control.sel_character[(other * 2) >> 1];
            score_rec_played(character);
            game_flow.phase = (uint16)9;
        }
    }
    else if (type == 2)
    {
        row = state->progress.data.match_count;
        winner = state->winner;
        state->progress.data.match_count = (row + 1);
        other = state->loser;
        character = match_control.sel_character[(winner * 2) >> 1];
        costume = match_control.sel_character[(other * 2) >> 1];
        score_rec_win(character, costume);
        other = state->loser;
        match_control.human_enabled[(other * 2) >> 1] = (uint16)0;
        other = state->loser;
        match_control.selection_retained[(other * 2) >> 1] = (uint16)0;
        winner = state->winner;
        match_rec_win(winner);
        game_flow.phase = (uint16)type;
    }
}

static uint32 match_finish_versus_result(MATCH_SESSION *state)
{
    uint32 rounds;
    uint32 type;
    uint32 side;
    uint32 other;
    MATCH_RESULT_WORD *entry;
    uint32 val;
    uint32 character;
    uint32 opponent;
    FUNCTION_MARKER(0x800B1104, "SLUS_004.02-BNS-logical-00");
    rounds = state->progress.data.match_count;
    type = state->result;
    state->progress.data.match_count = (rounds + 1);
    if (type == 1 || type == 2)
    {
        side = state->winner;
        match_rec_win(side);
        side = state->winner;
        entry = &state->variant.result.player[side];
        val = entry->half[0];
        entry->half[0] = (uint16)(val + 1);
        side = state->winner;
        other = state->loser;
        character = match_control.sel_character[(side * 2) >> 1];
        opponent = match_control.sel_character[(other * 2) >> 1];
        score_rec_win(character, opponent);
        side = state->winner;
        character = match_control.sel_character[(side * 2) >> 1];
        score_rec_played(character);
    }
    else if (type == 3)
    {
        side = match_control.primary_player;
        match_select_primary(side);
        val = state->variant.result.totals.half[0];
        state->variant.result.totals.half[0] = (uint16)(val + 1);
        character = match_control.sel_character[0];
        opponent = match_control.sel_character[1];
        score_rec_draw(character, opponent);
    }
    match_control.selection_retained[1] = (uint16)0;
    match_control.selection_retained[0] = (uint16)0;
    game_flow.phase = (uint16)0;
    return 0x800B0000;
}

static void match_finish_time_attack_result(MATCH_SESSION *state)
{
    uint32 winner;
    uint32 human;
    uint32 other;
    uint32 total;
    uint32 elapsed;
    uint32 row;
    uint32 character;
    uint32 costume;
    FUNCTION_MARKER(0x800B14B4, "SLUS_004.02-BNS-logical-00");
    winner = state->winner;
    human = state->human_side;
    if (winner == human)
    {
        total = state->progress.data.total_ticks;
        elapsed = state->progress.data.round_ticks;
        winner = state->winner;
        state->progress.data.carry_ticks = (0);
        state->progress.data.total_ticks = (total + elapsed);
        elapsed = state->progress.data.round_ticks;
        character = match_control.sel_character[(winner * 2) >> 1];
        costume = match_control.sel_costume[(winner * 2) >> 1];
        row = state->progress.data.battle_idx;
        match_rec_stage_result(row, character, costume, winner, elapsed);
        row = state->progress.data.battle_idx + 1;
        state->progress.data.battle_idx = (row);
        if (row < 10)
        {
            game_flow.phase = (uint16)2;
            return;
        }
        winner = state->winner;
        character = match_control.sel_character[(winner * 2) >> 1];
        costume = match_control.sel_costume[(winner * 2) >> 1];
        state->variant.result.player[0].word = (winner);
        state->variant.result.player[1].word = (character * 4 + costume);
        score_rec_time();
        winner = state->winner;
        character = match_control.sel_character[(winner * 2) >> 1];
        score_rec_played(character);
        winner = state->winner;
        match_control.human_enabled[(winner * 2) >> 1] = (uint16)0;
        game_flow_open_extra(13);
    }
    else
    {
        elapsed = state->progress.data.round_ticks;
        state->progress.data.carry_ticks = (elapsed);
        other = state->loser;
        match_control.human_enabled[(other * 2) >> 1] = (uint16)0;
        other = state->loser;
        match_control.selection_retained[(other * 2) >> 1] = (uint16)0;
        other = state->loser;
        character = match_control.sel_character[(other * 2) >> 1];
        score_rec_played(character);
        game_flow.phase = (uint16)9;
    }
}

static void match_finish_survival_result(MATCH_SESSION *state)
{
    uint32 loser;
    uint32 human;
    uint32 winner;
    uint32 character;
    uint32 costume;
    uint32 row;
    uint32 count;
    uint32 total;
    uint32 idx;
    uint32 score;
    FUNCTION_MARKER(0x800B1648, "SLUS_004.02-BNS-logical-00");
    loser = state->loser;
    human = state->human_side;
    winner = state->winner;
    character = match_control.sel_character[(loser * 2) >> 1];
    if (winner == human)
    {
        match_rec_win(human);
        row = state->progress.data.battle_idx;
        state->progress.data.battle_idx = (row + 1);
        count = state->variant.result.defeat_count[character];
        state->variant.result.defeat_count[character] = (uint16)(count + 1);
        total = 0;
        for (idx = 0; idx < 22; ++idx)
            total += state->variant.result.defeat_count[idx];
        state->variant.result.stage_key.word = (total);
        game_flow.phase = (uint16)2;
    }
    else
    {
        state->variant.result.player[0].word = (human);
        costume = match_control.sel_costume[(human * 2) >> 1];
        state->variant.result.player[1].word = ((character << 2) | costume);
        score = match_control.win_streak;
        score_rec_survival(human, character, score);
        match_control.human_enabled[(human * 2) >> 1] = (uint16)0;
        match_control.selection_retained[(human * 2) >> 1] = (uint16)0;
        score_rec_played(character);
        game_flow_open_extra(14);
    }
}

static uint32 match_prepare_survival_opponent(MATCH_SESSION *state)
{
    uint32 val;
    uint32 side;
    uint32 packed;
    uint32 random;
    uint32 flags;
    sint32 score;
    FUNCTION_MARKER(0x800B0B84, "SLUS_004.02-BNS-logical-00");
    val = score_survival_pos(state->variant.result.stage_key.word);
    state->variant.result.totals.word = (val);
    match_choose_survival_opponent(state);
    side = state->cpu_side;
    packed = state->variant.result.opponent.word;
    match_control.sel_character[(side * 2) >> 1] = (uint16)(packed >> 2);
    match_control.sel_costume[(side * 2) >> 1] = (uint16)(packed & 3);
    match_control.ai_enabled[(side * 2) >> 1] = 1;
    match_reconcile_costumes(side);
    actor_health_clear(side);
    score = (state->variant.result.stage_key.word);
    match_control.difficulty = (uint16)1;
    if (score < 5)
    {
        random = random_next_effect() & 0xFFFF;
        match_control.ai_level = (uint8)(random % 3 + 1);
    }
    else if (score < 10)
    {
        random = random_next_effect() & 0xFFFF;
        match_control.ai_level = (uint8)(random % 3 + 2);
    }
    else if (score < 20)
    {
        random = random_next_effect() & 0xFFFF;
        match_control.ai_level = (uint8)(random % 5 + 3);
    }
    else if (score < 50)
    {
        random = random_next_effect() & 0xFFFF;
        flags = frame_clock.sampled_tick;
        match_control.ai_level = (uint8)(random % 5 + 3);
        if (flags & 0x10)
            match_control.difficulty = (uint16)2;
    }
    else if (score % 10 == 0)
    {
        match_control.ai_level = (uint8)0;
    }
    else if (score % 5 == 3)
    {
        random = random_next_effect() & 0xFFFF;
        match_control.ai_level = (uint8)(random % 4 + 6);
        match_control.difficulty = (uint16)2;
    }
    else
    {
        random = random_next_effect() & 0xFFFF;
        flags = frame_clock.sampled_tick;
        match_control.ai_level = (uint8)(random % 7 + 3);
        if (flags & 0x14)
            match_control.difficulty = (uint16)2;
    }
    if (match_control.ai_level >= 10)
        match_control.ai_level = (uint8)9;
    if (match_control.difficulty >= 3)
        match_control.difficulty = (uint16)2;
    return 2;
}

static void match_arcade_build_roster(MATCH_SESSION *state)
{
    uint32 selection;
    uint32 character;
    uint32 costume;

    FUNCTION_MARKER(0x800B0794, "SLUS_004.02-BNS-logical-00");
    if (state->preserve_roster)
        return;
    selection = (match_control.human_enabled[0] == 0) * 2;
    character = match_control.sel_character[selection >> 1];
    costume = match_control.sel_costume[selection >> 1];
    match_build_ladder(state->variant.arcade.roster, character * 4 + costume);
    state->variant.arcade.final_round_latch = (0);
}

static void match_arcade_prepare_opponent(MATCH_SESSION *state)
{
    MATCH_LADDER_ENTRY *row;
    uint32 pad;
    uint32 offset;
    uint16 *character_slot;
    uint16 *costume_slot;

    FUNCTION_MARKER(0x800B08F8, "SLUS_004.02-BNS-logical-00");
    row = &state->variant.arcade.roster[state->progress.data.battle_idx];
    match_control.ai_level = (row->difficulty);
    if (state->human_count != 1)
        return;
    pad = state->cpu_side;
    offset = pad * 2;
    character_slot = &match_control.sel_character[offset >> 1];
    *character_slot = (row->character);
    costume_slot = &match_control.sel_costume[offset >> 1];
    *costume_slot = (row->costume);
    match_control.ai_enabled[offset >> 1] = 1;
    match_reconcile_costumes(pad);
    row->character = ((uint8)*character_slot);
    row->costume = ((uint8)*costume_slot);
}

static uint32 match_arcade_select_final_boss(MATCH_LADDER_ENTRY *rows)
{
    FUNCTION_MARKER(0x800B2870, "SLUS_004.02-BNS-logical-00");
    rows[9].character = (uint8)20;
    return 20;
}

uint32 match_arcade_prompt_kind(MATCH_SESSION *context, uint32 actor_idx)
{
    uint32 state, phase;
    FUNCTION_MARKER(0x800B1CA8, "SLUS_004.02-BNS-logical-00");
    state = context->human_count;
    if (state == 1)
    {
        if (actor_idx == context->human_side)
            return match_control.human_enabled[((actor_idx << 1)) >> 1] ? 3 : 1;
        if (context->selection_transition)
            return 2;
        if (match_control.join_locked)
            return 2;
        return context->challenger_active == 0;
    }
    if (state != 2)
        return 0;
    phase = context->result;
    if (!phase || phase == 3)
        return 0;
    if (context->loser != actor_idx)
        return 0;
    return (frame_clock.sampled_tick & 0x18) ? 2 : 0;
}

uint32 match_team_prompt_kind(MATCH_SESSION *context, uint32 actor_idx)
{
    uint32 state;
    FUNCTION_MARKER(0x800B1D8C, "SLUS_004.02-BNS-logical-00");
    state = context->human_count;
    if (state == 1)
    {
        if (actor_idx != context->human_side)
            return 1;
        return match_control.human_enabled[((actor_idx << 1)) >> 1] ? 4 : 1;
    }
    if (state == 2 && !actor_idx)
        return 4;
    return 0;
}

uint32 match_time_attack_prompt_kind(MATCH_SESSION *context, uint32 actor_idx)
{
    FUNCTION_MARKER(0x800B1E08, "SLUS_004.02-BNS-logical-00");
    if (actor_idx != context->human_side)
        return 5;
    return match_control.human_enabled[((actor_idx << 1)) >> 1] ? 3 : 1;
}

uint32 match_survival_prompt_kind(MATCH_SESSION *context, uint32 actor_idx)
{
    FUNCTION_MARKER(0x800B1E48, "SLUS_004.02-BNS-logical-00");
    if (actor_idx != context->human_side)
        return 6;
    return match_control.human_enabled[((actor_idx << 1)) >> 1] ? 8 : 2;
}

uint32 match_arcade_latch_final_round(void)
{
    uint32 mode, active, first, second, limit;
    FUNCTION_MARKER(0x80051204, "SLUS_004.02");
    mode = match_control.session.mode;
    if (mode != 0 && mode != 3)
        return 0;
    if (match_control.session.progress.data.battle_idx != 9)
        return 0;
    active = match_control.session.human_count;
    if (active != 1 || match_control.session.variant.arcade.final_round_latch || match_control.join_locked)
        return 0;
    first = match_control.session.human_side;
    second = match_control.session.cpu_side;
    limit = round_state.wins_required;
    if ((sint16)actor_combat[second].win_count >= (sint32)limit)
        return 0;
    if ((sint16)actor_combat[first].win_count <= 0)
        return 0;
    match_control.session.variant.arcade.final_round_latch = (active);
    return 1;
}

static uint32 match_update_special_selection_status(void)
{
    uint32 idx;
    FUNCTION_MARKER(0x80051304, "SLUS_004.02");
    match_control.session.selection_status = (uint8)0;
    for (idx = 0; idx < 2; ++idx)
    {
        if ((sint16)actor_identity[idx].character == 20)
            match_control.session.selection_status = ((uint8)(match_control.session.selection_status | (1 << idx)));
    }
    return 0;
}

uint32 match_update_selection_modifier(uint32 pad)
{
    uint32 buttons;
    uint32 result;

    FUNCTION_MARKER(0x80050EE4, "SLUS_004.02");
    buttons = pad_input.held[((pad << 1)) >> 1];
    result = buttons ^ 0x80C;
    if (buttons & 0x800)
    {
        result = result == 0;
        match_control.session.options.data.selection.data.modifier = (uint8)(result);
    }
    return result;
}

uint32 match_reset_result_totals(void)
{
    uint32 idx;

    FUNCTION_MARKER(0x8005135C, "SLUS_004.02");
    for (idx = 0; idx < 10; ++idx)
    {
        match_control.session.variant.result.totals.word = (uint32)(0);
        match_control.session.variant.result.stage_key.half[1] = (uint16)(0);
        match_control.session.variant.result.stage_key.byte[0] = (uint8)(0);
        match_control.session.variant.result.stage_key.byte[1] = (uint8)(0);
    }
    return 0;
}

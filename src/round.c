#include <string.h>

#include "round.h"
#include "game_functions.h"

static uint32 round_update_result_flags(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);

static const uint8 round_pause_label_0[7] = "CANCEL";
static const uint8 round_pause_label_1[8] = "COMMAND";
static const uint8 round_pause_label_2[6] = "RESET";
static const uint8 round_pause_label_3[6] = "RULES";
static const uint8 round_pause_prefix[11] = "%c%f%H%V%p";
static const uint8 round_pause_header[20] = "%p%c%f%H%V%dP PAUSE";
static const uint8 *const round_pause_labels[4] = {round_pause_label_0, round_pause_label_1, round_pause_label_2, round_pause_label_3};

static const uint8 round_stage_clear_format[22] = "%f%c%H%VSTAGE CLEAR!!";

ROUND_STATE round_state;

static uint32 round_begin_winner_pose(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
static uint32 round_sync_finish_pose(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
static uint32 round_begin_loser_pose(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
static uint32 round_select_finish_phase(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);

static uint32 round_has_end_condition(void)
{
    const ACTOR_IDENTITY *actor;
    FUNCTION_MARKER(0x8003E370, "SLUS_004.02");
    if (match_control.session.mode == 8)
    {
        if (!force_script.end_active)
        {
            actor = force_primary_actor();
            if ((sint32)actor_health[((uint32)(actor - actor_identity))].cur <= 0)
                return 1;
        }
        else
        {
            if ((sint32)actor_health[0].cur <= 0)
                return 1;
            if ((sint32)actor_health[1].cur <= 0)
                return 1;
        }
    }
    else
    {
        if (!actor_health[0].cur)
            return 1;
        if (!actor_health[1].cur)
            return 1;
    }
    return (sint32)round_state.time_left <= 0;
}

uint32 round_play_result_cue(void)
{
    uint32 flags, sound;
    FUNCTION_MARKER(0x8003DEC0, "SLUS_004.02");
    if (round_state.phase_ticks != 1)
        return 1;
    flags = round_state.result_flags;
    if (flags & 1)
        sound = sound_event_code(19);
    else if (flags & 8)
        sound = sound_event_code(25);
    else if (flags & 4)
        sound = sound_event_code(21);
    else if (flags & 16)
        sound = sound_event_code(24);
    else
        sound = sound_event_code(26);
    return sound_play_effect(0, sound, 0);
}

uint32 round_play_winner_cue(void)
{
    uint32 notify, side, flags, result;
    sint32 first, second;
    FUNCTION_MARKER(0x8003E060, "SLUS_004.02");
    if (round_state.phase_ticks != 1)
        return 1;
    notify = match_control.session.result != 0;
    first = (sint16)actor_combat[0].round_result;
    second = (sint16)actor_combat[1].round_result;
    if (first == second)
        result = sound_play_common(0x1014);
    else
    {
        side = second >= first;
        flags = match_control.input_mask;
        if (flags == 3 || match_control.session.mode == 2)
        {
            result = round_play_character_cue(&actor_identity[side]);
            if (!result)
                result = effects_spawn_type16();
            else
                result = sound_play_common(0x1011);
        }
        else
        {
            flags = match_control.input_mask;
            if ((flags >> side) & 1)
                result = sound_play_common(0x1011);
            else
            {
                sound_play_common(0x1012);
                result = match_control.session.options.data.early_result_policy;
                if (!result)
                    notify = 0;
            }
        }
    }
    if (notify)
        return music_begin_fade(0);
    return result;
}

uint32 round_update(void)
{
    uint32 state, val, mode, first, second, physical_slot, animation, len;
    const ACTOR_IDENTITY *force_actor;
    sint32 frame, outcome;
    FUNCTION_MARKER(0x8003CB84, "SLUS_004.02");
    state = round_state.phase;
    if ((sint32)state >= 2)
        round_state.phase_ticks = (round_state.phase_ticks + 1);
    switch (state)
    {
        case 0:
            val = round_state.sim_tick + 1;
            round_state.sim_tick = (val);
            if (round_state.number == 1)
            {
                if ((sint32)val < 151)
                    return 0x800B0000;
            }
            else if ((sint32)val < 91)
            {
                return 0x800B0000;
            }
            if (match_control.session.mode != 5)
                actor_set_all_input_modes(1);
            round_state.phase = (1);
            return 1;
        case 1:
            round_state.sim_tick = (round_state.sim_tick + 1);
            val = round_has_end_condition();
            mode = match_control.session.mode;
            round_state.finish_result = (val);
            if (mode == 8)
                match_control.join_locked = (uint16)1;
            if (!val)
            {
                if (!round_state.timer_disabled)
                    round_state.time_left = (round_state.time_left - 1);
                val = match_control.session.progress.data.round_ticks + 1;
                match_control.session.progress.data.round_ticks = (val);
                return val;
            }
            actor_health_update_ratio(&actor_identity[0], &actor_identity[1]);
            round_update_result_flags(&actor_identity[0], &actor_identity[1]);
            match_resolve_round(&actor_identity[0], &actor_identity[1]);
            actor_health_save_round(&actor_identity[0], &actor_identity[1]);
            if (match_control.session.result && !match_control.session.mode)
            {
                first = match_control.session.human_mask;
                second = match_control.session.loser;
                if ((first >> (second & 31)) & 1)
                    match_control.join_locked = (uint16)1;
            }
            round_sync_finish_pose(&actor_identity[0], &actor_identity[1]);
            round_state.animation_done[0] = (0);
            val = round_state.result_flags;
            round_state.animation_done[1] = (0);
            if (val & 1)
            {
                round_state.phase_timeout = (90);
                actor_input_state.mode[2] = 0;
                actor_input_state.mode[1] = 0;
                actor_input_state.mode[0] = 0;
            }
            else
            {
                round_state.phase_timeout = (240);
            }
            round_state.phase = (2);
            round_state.phase_ready = (0);
            return 0x80090000;
        case 2:
            actor_update_input_mode(&actor_identity[0]);
            actor_update_input_mode(&actor_identity[1]);
            if (match_control.session.mode == 8)
                actor_update_input_mode(&actor_identity[2]);
            mode = match_control.session.mode;
            if (mode == 7)
            {
                if (round_state.phase_ticks == 16)
                {
                    match_control.session.variant.result.player[0].word = (1);
                    outcome = (sint16)actor_combat[0].round_result;
                    match_control.hud_enabled = (uint16)0;
                    round_state.reset_request = (1);
                    if (outcome < 0)
                    {
                        camera_init_finish_view(&actor_identity[0], actor_health[0].cur);
                        round_state.presentation_phase = (6);
                        match_control.session.variant.result.totals.byte[0] = (uint8)0;
                    }
                    else
                    {
                        camera_init_finish_view(&actor_identity[1], actor_health[1].cur);
                        round_state.presentation_phase = (mode);
                        match_control.session.variant.result.totals.byte[0] = (uint8)1;
                    }
                }
                else if ((sint32)match_control.session.variant.result.player[0].word > 0)
                {
                    if (replay_is_finished())
                    {
                        particles_clear();
                        ground_effects_reset();
                        actor_reset_sound_sequence(&actor_identity[0]);
                        actor_reset_sound_sequence(&actor_identity[1]);
                        first = match_control.session.variant.result.player[0].word;
                        second = match_control.session.variant.result.player[1].word;
                        if ((sint32)first < (sint32)second)
                        {
                            round_state.reset_request = (1);
                            effects_reset_pool();
                            round_state.phase_ticks = (round_state.phase_ticks - 1);
                            val = match_control.session.variant.result.player[0].word;
                            outcome = (sint16)actor_combat[0].round_result;
                            match_control.session.variant.result.player[0].word = (val + 1);
                            round_state.presentation_phase = (outcome < 0 ? 3 : 4);
                        }
                        else
                        {
                            match_control.hud_enabled = (uint16)1;
                        }
                    }
                    else
                    {
                        round_state.phase_ticks = (round_state.phase_ticks - 1);
                    }
                }
            }
            if ((round_state.result_flags & 31) && round_state.phase_ticks == 90)
                round_state.phase_ready = (1);
            val = round_state.phase_ready;
            if (!val)
                return val;
            actor_input_state.mode[2] = 0;
            actor_input_state.mode[1] = 0;
            actor_input_state.mode[0] = 0;
            actor_reset_sound_sequence(&actor_identity[0]);
            actor_reset_sound_sequence(&actor_identity[1]);
            sound_key_off_voice_zero();
            mode = match_control.session.mode;
            if (mode == 8)
            {
                force_actor = force_primary_actor();
                if ((sint16)actor_combat[(uint32)(force_actor - actor_identity)].round_result == 1)
                {
                    music_begin_fade(0);
                    round_state.phase_ticks = (0);
                    round_state.phase = (mode);
                    return 0x80090000;
                }
                round_state.phase = (9);
                return 9;
            }
            round_state.phase = (3);
            goto prepare_next;
        case 3:
        prepare_next:
            if (match_control.session.mode != 7)
            {
                round_state.reset_request = (1);
                round_state.phase = (4);
                return 4;
            }
            outcome = (sint16)actor_combat[0].round_result;
            round_state.presentation_phase = (2);
            if (outcome < 0 && actor_combat[1].ai_enabled)
                actor_health[0].cur = (1);
            if ((sint16)actor_combat[1].round_result < 0 && actor_combat[0].ai_enabled)
                actor_health[1].cur = (1);
            round_begin_winner_pose(&actor_identity[0], &actor_identity[1]);
            round_select_finish_phase(&actor_identity[0], &actor_identity[1]);
            if (round_is_finish_presentation())
                round_begin_loser_pose(&actor_identity[0], &actor_identity[1]);
            actor_pose_clear_blend_progress();
            val = match_control.session.variant.result.player[0].word;
            round_state.phase = (5);
            match_control.session.variant.result.player[0].word = (val + 1);
            goto reset_round;
        case 4:
            val = replay_is_finished();
            if (!val)
                return val;
            actor_pose_workspace.blend_hold_updates = (2);
            particles_clear();
            ground_effects_reset();
            actor_reset_sound_sequence(&actor_identity[0]);
            actor_reset_sound_sequence(&actor_identity[1]);
            if (!match_control.session.result && ((match_pressed_buttons() & 0x800) || round_state.skip_requested))
            {
                sound_stop_unreserved_voices(0);
                goto finish_round;
            }
            round_begin_winner_pose(&actor_identity[0], &actor_identity[1]);
            if (!(round_state.result_flags & 1))
            {
                actor_render_update_frame(&actor_identity[0], REPLAY_TRACK_FIRST);
                actor_render_update_frame(&actor_identity[1], REPLAY_TRACK_OTHER);
            }
            round_select_finish_phase(&actor_identity[0], &actor_identity[1]);
            if (round_is_finish_presentation())
                round_begin_loser_pose(&actor_identity[0], &actor_identity[1]);
            actor_pose_clear_blend_progress();
            sound_stop_unreserved_voices(0);
            round_state.phase = (round_state.phase + 1);
            goto reset_round;
        case 5:
        reset_round:
            actor_pose_workspace.blend_hold_updates = (2);
            round_state.phase_timeout = (300);
            round_state.animation_done[0] = (0);
            round_state.animation_done[1] = (0);
            round_state.phase_ticks = (0);
            round_state.phase_ready = (0);
            val = round_state.phase;
            first = match_control.session.options.data.restore_health;
            round_state.phase = (val + 1);
            if (first)
            {
                first = actor_health[0].saved;
                second = actor_health[1].saved;
                actor_health[0].cur = (first);
                actor_health[1].cur = (second);
            }
            goto wait_round;
        case 6:
        wait_round:
            val = round_state.presentation_phase;
            actor_pose_workspace.blend_hold_updates = (2);
            if (val == 2)
            {
                if (round_state.phase_ticks == 75)
                    round_state.phase_ready = (1);
            }
            else if (val - 6 < 2)
            {
                mode = match_control.session.mode;
                if (round_state.phase_ticks == (mode == 7 ? 240 : 60))
                    round_state.phase_ready = (1);
            }
            else if (val == 5)
            {
                for (physical_slot = 0; physical_slot < 2; ++physical_slot)
                {
                    outcome = (sint16)actor_combat[physical_slot].finish_pose;
                    if (outcome > 0)
                    {
                        ACTOR_ANIMATION_REFERENCE finish_src = actor_motion.playback[physical_slot].animation;
                        animation = actor_motion_animation_identity(&finish_src);
                        const ACTOR_ANIMATION_RECORD_WIRE *finish_wire = animation_resource_rec_view(animation_resource_payload_input(&finish_src, animation));
                        len = finish_wire ? finish_wire->pose_frames : (uint8)animation_record_field(actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{animation}}), pose_frames);
                        frame = (sint16)actor_motion.playback[physical_slot].frame;
                        if (frame < (sint32)(len - 1))
                            continue;
                    }
                    round_state.animation_done[physical_slot] = 1;
                }
                if (round_state.animation_done[0] && round_state.animation_done[1])
                    round_state.phase_ready = (1);
            }
            val = round_state.phase_timeout - 1;
            round_state.phase_timeout = (val);
            if ((sint32)val < 0)
                round_state.phase_timeout = (0);
            if (match_pressed_buttons() & 0x800)
                sound_stop_unreserved_voices(0);
            if (!round_state.phase_ready && (sint32)round_state.phase_timeout > 0 && (match_control.session.result || !round_state.skip_requested || (sint32)round_state.phase_ticks < 2))
            {
                val = match_pressed_buttons() & 0x800;
                if (!val)
                    return val;
            }
        finish_round:
            round_state.phase = (9);
            goto finish;
        case 7:
            round_state.phase = (1);
            return 1;
        case 8:
            text_render_native(round_stage_clear_format, 2, 8, 41, 112);
            if ((sint32)round_state.phase_ticks >= 300 || ((match_pressed_buttons() & 0x800) && round_state.result_skip_gate))
                round_state.phase = (9);
            force_actor = force_primary_actor();
            val = (uint32)(force_actor - actor_identity);
            actor_input_state.mode[val] = (2);
            return actor_update_scripted_held(force_actor);
        case 9:
        finish:
            val = match_arcade_latch_final_round();
            if (val)
            {
                val = 10;
                round_state.phase = (val);
            }
            return val;
        default:
            return 0x80020000;
    }
}

static uint32 round_reset_phase(void)
{
    FUNCTION_MARKER(0x8003CB48, "SLUS_004.02");
    round_state.phase = (0);
    round_state.animation_done[0] = (0);
    round_state.animation_done[1] = (0);
    round_state.phase_ticks = (0);
    return 0x80090000;
}

uint32 round_is_active(void)
{
    FUNCTION_MARKER(0x8003CB6C, "SLUS_004.02");
    return round_state.phase - 1 < 2;
}

static uint32 round_clear_reset(void)
{
    FUNCTION_MARKER(0x8003EBF0, "SLUS_004.02");
    round_state.reset_request = (0);
    return 0x80090000;
}

uint32 round_apply_reset(void)
{
    FUNCTION_MARKER(0x8003EBFC, "SLUS_004.02");
    if (round_state.reset_request)
    {
        replay_begin_playback(0);
        particles_clear();
        ground_effects_reset();
        if (round_state.reset_request == 2)
            replay_reserved_hook();
    }
    round_state.reset_request = (0);
    return 0x80090000;
}

uint32 round_update_pause(void)
{
    uint32 first = 0;
    uint32 second = 0;
    uint32 pad;
    uint32 cur;
    uint32 prev;
    uint32 result;
    FUNCTION_MARKER(0x8002B798, "SLUS_004.02");
    if (match_control.session.mode == 5)
    {
        if (!round_state.replay_state)
        {
            if (round_state.pause.training_entry)
            {
                pad = match_control.primary_player;
                first = pad == 0;
                second = pad == 1;
            }
            else
            {
                pad = match_control.primary_player;
                if (!pad)
                    first = (pad_input.pressed[0] & 0x800) != 0;
                if (pad == 1)
                    second = (pad_input.pressed[1] & 0x800) != 0;
            }
        }
    }
    else
    {
        if (match_control.human_enabled[0])
            first = (pad_input.pressed[0] & 0x800) != 0;
        if (match_control.human_enabled[1])
            second = (pad_input.pressed[1] & 0x800) != 0;
    }
    if (match_control.session.options.data.pause_enabled && round_state.phase == 1)
    {
        if (!round_state.pause.owner)
        {
            if (first)
                round_state.pause.owner = (1);
            if (second)
                round_state.pause.owner = (2);
        }
    }
    else
    {
        round_state.pause.owner = (0);
    }
    if (round_state.pause.menu_action == 1)
    {
        round_state.pause.owner = (0);
        round_state.pause.menu_action = (uint8)0;
    }
    if (round_state.pause.resume_request)
    {
        round_state.pause.owner = (0);
        round_state.pause.resume_request = (0);
    }
    cur = round_state.pause.owner;
    prev = round_state.pause.prev_owner;
    if (cur != prev)
    {
        if (cur)
        {
            round_state.pause.menu_cursor = (uint8)255;
            music_volume_fade(30, 20);
        }
        else
        {
            round_state.pause.menu_action = (uint8)0;
            music_volume_fade(127, 20);
        }
    }
    cur = round_state.pause.owner;
    round_state.pause.prev_owner = (cur);
    result = round_state.sim_tick;
    round_state.pause.sim_owner = (cur);
    if (!result)
        round_state.pause.sim_owner = (0);
    return result;
}

uint32 round_count_flagged_actors(void)
{
    uint32 first;
    uint32 second;
    uint32 count;
    FUNCTION_MARKER(0x80045878, "SLUS_004.02");
    first = actor_combat[0].flagged;
    second = actor_combat[1].flagged;
    count = first != 0;
    if (second)
        ++count;
    if (match_control.session.mode == 8 && actor_combat[2].flagged)
        ++count;
    return count;
}

uint32 round_save_snapshot(ROUND_SNAPSHOT *output)
{
    uint32 result;
    FUNCTION_MARKER(0x8002A384, "SLUS_004.02");
    if (round_state.round_cap < 2)
    {
        round_state.number = (0);
        actor_combat[0].win_count = (uint16)0;
        actor_combat[1].win_count = (uint16)0;
    }
    output->number = round_state.number;
    output->wins[0] = (sint16)actor_combat[0].win_count;
    result = (sint16)actor_combat[1].win_count;
    output->wins[1] = result;
    return result;
}

uint32 round_restore_snapshot(const ROUND_SNAPSHOT *src)
{
    FUNCTION_MARKER(0x8002A3E0, "SLUS_004.02");
    round_state.number = (src->number);
    actor_combat[0].win_count = ((uint16)src->wins[0]);
    actor_combat[1].win_count = ((uint16)src->wins[1]);
    return 0x800A9228;
}

static uint32 round_begin_winner_pose(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 variant, val;
    FUNCTION_MARKER(0x8003E8C8, "SLUS_004.02");
    ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    variant = frame_clock.i & 1;
    if ((sint16)combat_actor->round_result > 0)
    {
        combat_actor->finish_pose = ((uint16)(variant + 1));
        actor_pose_reset_blend(actor);
        return actor_motion_begin_variant_pose(actor, opponent, variant);
    }
    val = (sint16)combat_opponent->round_result;
    if ((sint32)val <= 0)
        return variant + 1;
    combat_opponent->finish_pose = ((uint16)(variant + 1));
    actor_pose_reset_blend(opponent);
    return actor_motion_begin_variant_pose(opponent, actor, variant);
}

static uint32 round_sync_finish_pose(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 val, first, result;
    FUNCTION_MARKER(0x8003E95C, "SLUS_004.02");
    ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    result = round_state.result_flags & 1;
    if (!result)
        return result;
    first = (sint16)combat_actor->round_result;
    result = (sint16)combat_opponent->round_result;
    val = combat_actor->round_result;
    if (first == result)
    {
        combat_actor->finish_pose = (uint16)0;
        combat_opponent->finish_pose = (uint16)0;
    }
    else
    {
        if ((sint32)first < 0)
        {
            combat_actor->finish_pose = ((uint16)val);
            result = (sint16)combat_opponent->round_result;
        }
        val = combat_opponent->round_result;
        if ((sint32)result < 0)
            combat_opponent->finish_pose = ((uint16)val);
    }
    return result;
}

static uint32 round_begin_loser_pose(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 val;
    FUNCTION_MARKER(0x8003E9BC, "SLUS_004.02");
    const ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    if ((sint16)combat_actor->round_result < 0)
    {
        if (actor_health[(uint32)(actor - actor_identity)].cur)
            actor_motion_begin_pose_3436(actor, opponent);
        else
            actor_motion_begin_pose_3429(actor, opponent);
    }
    val = (sint16)combat_opponent->round_result;
    if ((sint32)val >= 0)
        return val;
    if (actor_health[(uint32)(opponent - actor_identity)].cur)
        return actor_motion_begin_pose_3436(opponent, actor);
    return actor_motion_begin_pose_3429(opponent, actor);
}

static uint32 round_activate_actor_slot(uint32 idx)
{
    uint32 object = 0x800A9228 + idx * 6284;
    FUNCTION_MARKER(0x8002B98C, "SLUS_004.02");
    actor_combat[2].active = (uint8)0;
    actor_combat[1].active = (uint8)0;
    actor_combat[0].active = (uint8)0;
    actor_combat[idx].active = (uint8)1;
    return object;
}

static uint32 round_select_finish_phase(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 mode, limit, val;
    sint32 wins;
    FUNCTION_MARKER(0x8003EA5C, "SLUS_004.02");
    ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    mode = match_control.session.mode;
    if (mode == 6)
        goto inactive;
    wins = (sint16)combat_actor->win_count;
    limit = round_state.wins_required;
    if (wins < (sint32)limit && (sint16)combat_opponent->win_count < (sint32)limit)
        goto select_winner;
    if (match_control.session.options.data.early_result_policy == 1)
        goto select_winner;
    if (!combat_actor->ai_enabled && (sint16)combat_actor->finish_pose > 0)
    {
        val = 3;
        goto first;
    }
    if (!combat_opponent->ai_enabled && (sint16)combat_opponent->finish_pose > 0)
        goto select_winner;
    if ((sint16)combat_actor->finish_pose > 0)
    {
        val = actor_health[(uint32)(opponent - actor_identity)].cur;
        stage_scene.attenuation_distance = 10000;
        camera_init_finish_view(opponent, val);
        val = 7;
        goto second;
    }
    if ((sint16)combat_opponent->finish_pose > 0)
    {
        val = actor_health[(uint32)(actor - actor_identity)].cur;
        stage_scene.attenuation_distance = 10000;
        camera_init_finish_view(actor, val);
        val = 6;
        goto first;
    }
    goto neither;
select_winner:
    if ((sint16)combat_actor->finish_pose > 0)
    {
        val = 3;
        goto first;
    }
    if ((sint16)combat_opponent->finish_pose > 0)
    {
        val = 4;
        goto second;
    }
neither:
    round_state.presentation_phase = (2);
inactive:
    combat_opponent->active = (uint8)1;
    combat_actor->active = (uint8)1;
    return 1;
first:
    round_state.presentation_phase = (val);
    return round_activate_actor_slot((uint32)(actor - actor_identity));
second:
    round_state.presentation_phase = (val);
    return round_activate_actor_slot((uint32)(opponent - actor_identity));
}

static uint32 round_update_pause_menu(uint32 paused)
{
    WORK_ORDERING_TABLE *disp_header;
    PSX_RECT rect;
    uint8 text[24];
    uint32 disabled;
    uint32 cooldown;
    uint32 *ordering_entry;
    uint32 packet;
    uint32 x;
    uint32 y;
    uint32 width;
    uint32 height;
    uint32 menu_height = 65;
    uint32 count = 3;
    uint32 input;
    uint32 row;
    const uint8 *const *table;
    uint32 flags;
    FUNCTION_MARKER(0x800780BC, "SLUS_004.02");
    disabled = frame_clock.catch_up_frame;
    if (disabled)
        return disabled;
    cooldown = round_state.pause.menu_cooldown;
    if (cooldown)
    {
        --cooldown;
        round_state.pause.menu_cooldown = ((uint8)cooldown);
        return cooldown;
    }
    ordering_entry = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    y = ((uint16)render_viewport.y);
    width = ((uint16)render_viewport.w);
    height = ((uint16)render_viewport.h);
    x = ((uint16)render_viewport.x);
    rect.x = (sint16)x;
    rect.y = (sint16)y;
    rect.w = (sint16)width;
    rect.h = (sint16)(height - 32);
    packet = graphics_append_native_draw_area(ordering_entry, packet, &rect);
    work_memory.packet_cursor = packet;
    if (match_control.session.mode == 7)
    {
        menu_height = 85;
        count = 4;
    }
    input = (paused == 1 ? pad_input.pressed[0] : pad_input.pressed[1]);
    if (round_state.pause.menu_cooldown)
        input = 0;
    if (input & 0x1000)
    {
        uint32 sel = round_state.pause.menu_cursor;
        sel = sel ? sel - 1 : count - 1;
        round_state.pause.menu_cursor = ((uint8)sel);
        sound_play_effect(0, 0x546C, 0);
    }
    if (input & 0x4000)
    {
        uint32 sel = round_state.pause.menu_cursor + 1;
        round_state.pause.menu_cursor = ((uint8)(sel % count));
        sound_play_effect(0, 0x546C, 0);
    }
    if (input & 0x8F0)
    {
        uint32 sel;
        round_state.pause.menu_cooldown = (uint8)2;
        sel = round_state.pause.menu_cursor;
        round_state.pause.menu_action = ((uint8)(sel + 1));
        sound_play_effect(0, 0x50F4, 0);
    }
    y = 104;
    table = round_pause_labels;
    for (row = 0; row < count; ++row)
    {
        const uint8 *label = *table;
        uint32 len = (uint32)strlen((const char *)label);
        uint32 centered_x = 184 - (((len << 3) + len) >> 1);
        uint8 *end = text + sizeof(round_pause_prefix) - 1;
        uint32 color;
        memcpy(text, round_pause_prefix, sizeof(round_pause_prefix));
        memcpy(end, label, len + 1);
        color = row == round_state.pause.menu_cursor ? 2 : 6;
        text_render_native(text, color, (uint32)0, centered_x, y, (uint32)0);
        y += 20;
        ++table;
    }
    ordering_entry = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    packet = graphics_append_native_three_word_packet(ordering_entry, packet, 0x60301000, 0x00640094, (menu_height << 16) | 0x48);
    ordering_entry = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_three_word_packet(ordering_entry, packet, 0x60E0E0E0, 0x00620093, ((menu_height + 4) << 16) | 0x4A);
    flags = frame_clock.sampled_tick;
    work_memory.packet_cursor = packet;
    if (flags & 0x20)
    {
        if (paused == 1)
            x = 32;
        else
        {
            x = render_viewport.x;
            width = render_viewport.w;
            x = x + width - 136;
        }
        text_render_native(round_pause_header, (uint32)7, (uint32)5, (uint32)1, x, (uint32)120, paused);
    }
    ordering_entry = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    x = ((uint16)render_viewport.x);
    width = ((uint16)render_viewport.w);
    rect.x = (sint16)x;
    rect.y = 98;
    rect.w = (sint16)width;
    rect.h = (sint16)(menu_height + 4);
    packet = graphics_append_native_draw_area(ordering_entry, packet, &rect);
    x = ((uint16)render_viewport.x);
    y = ((uint16)render_viewport.y);
    disp_header = work_memory.ordering_table;
    rect.w = render_viewport.w;
    rect.h = render_viewport.h;
    work_memory.packet_cursor = packet;
    rect.x = (sint16)x;
    rect.y = (sint16)y;
    ordering_entry = graphics_game_ordering_entry(disp_header, 2);
    packet = graphics_append_native_draw_area(ordering_entry, packet, &rect);
    x = ((uint16)render_viewport.x);
    y = ((uint16)render_viewport.y);
    width = ((uint16)render_viewport.w);
    disp_header = work_memory.ordering_table;
    rect.h = render_viewport.h;
    work_memory.packet_cursor = packet;
    rect.x = (sint16)x;
    rect.y = (sint16)y;
    rect.w = (sint16)width;
    ordering_entry = graphics_game_ordering_tail(disp_header);
    packet = graphics_append_native_draw_area(ordering_entry, packet, &rect);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 round_update_result_flags(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 timer, first, second, flags;
    const ACTOR_IDENTITY *winner;
    FUNCTION_MARKER(0x8003E474, "SLUS_004.02");
    timer = round_state.time_left;
    first = actor_health[(uint32)(actor - actor_identity)].ratio;
    second = actor_health[(uint32)(opponent - actor_identity)].ratio;
    flags = (sint32)timer < 1;
    if (first == second)
    {
        flags |= 32;
        if (!first)
            flags |= 6;
    }
    else
    {
        winner = actor;
        if (second < first)
            actor = opponent;
        else
            winner = opponent;
        if (!actor_health[(uint32)(actor - actor_identity)].ratio)
        {
            first = actor_health[(uint32)(winner - actor_identity)].ratio;
            flags |= 2;
            if (first == 4096)
                flags |= 8;
            else if (first < 205)
                flags |= 16;
        }
    }
    round_state.result_flags = ((uint16)flags);
    return 0x800B0000;
}

uint32 round_begin(void)
{
    uint32 val;
    uint32 buttons;
    uint32 mode;
    const ACTOR_IDENTITY *primary;
    const ACTOR_IDENTITY *first;
    const ACTOR_IDENTITY *second;

    FUNCTION_MARKER(0x8002A914, "SLUS_004.02");
    /* The audited native prefix excludes reads of an unassigned third actor */
    frame_clock_adjust_draw_hold(1);
    round_state.sim_tick = (0);
    val = round_state.number;
    round_state.prev_sim_tick = (0);
    mode = match_control.session.mode;
    round_state.number = (val + 1);
    if (mode != 8 || !match_control.session.progress.data.battle_idx)
        round_state.time_left = ((match_control.round_time_setting + 2) * 600);
    round_state.finish_result = (0);
    round_state.presentation_phase = (0);
    round_state.simulation_hold = (0);
    round_state.pause.owner = (0);
    round_state.pause.prev_owner = (0);
    round_state.pause.sim_owner = (0);
    actor_set_all_input_modes(0);
    round_state.result_flags = (uint16)0;
    camera_reset_manual();
    round_state.replay_start_recorded = (0);
    round_state.skip_requested = (0);
    round_state.replay_state = (0);
    round_state.flagged_actor_count = (0);
    round_reset_phase();
    round_state.character15_button_variant[0] = (0);
    round_state.character15_button_variant[1] = (0);
    if ((sint16)actor_identity[0].character == 15)
    {
        actor_choose_random_motion_character(&actor_identity[0]);
        if (match_control.session.mode == 8)
        {
            if (!force_player.human_pad)
                buttons = pad_input.held[0];
            else
                buttons = pad_input.held[1];
        }
        else
        {
            buttons = pad_input.held[0];
        }
        if (buttons & 0x4000)
            round_state.character15_button_variant[0] = (1);
    }
    if ((sint16)actor_identity[1].character == 15)
    {
        actor_choose_random_motion_character(&actor_identity[1]);
        if (pad_input.held[1] & 0x4000)
            round_state.character15_button_variant[1] = (1);
    }
    actor_motion_prepare(0);
    actor_motion_load_pending();
    actor_motion_bind_characters();
    actor_contact_select_segs(&actor_identity[0]);
    actor_contact_select_segs(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_contact_select_segs(&actor_identity[2]);
    replay_reset_control(2);
    actor_pose_reset_blend(&actor_identity[0]);
    actor_pose_reset_blend(&actor_identity[1]);
    if (match_control.session.mode == 8)
        actor_pose_reset_blend(&actor_identity[2]);
    stage_scene_reset_view_yaw();
    effects_reset();
    stage_scene_draw_objects();
    sound_stop_unreserved_voices(round_state.number != 1);
    actor_contact_init_samples();
    particles_reset_history();
    ground_effects_init();
    camera_stop_shake();
    actor_render_reset_hit_flash();
    actor_clear_input(&actor_identity[0]);
    actor_clear_input(&actor_identity[1]);
    mode = match_control.session.mode;
    if (mode == 8)
    {
        actor_clear_input(&actor_identity[2]);
        if (match_control.session.mode == mode)
            goto reset_team;
    }
    if (match_control.session.mode == 7)
    {
        actor_reset_round(&actor_identity[0], &actor_identity[1], 1);
        actor_reset_round(&actor_identity[1], &actor_identity[0], 1);
        actor_reset_round(&actor_identity[2], &actor_identity[0], 1);
        actor_lock_reaction(&actor_identity[2]);
    }
    else
    {
        actor_reset_round(&actor_identity[0], &actor_identity[1], 1);
        actor_reset_round(&actor_identity[1], &actor_identity[0], 1);
    }
    goto reset_common;

reset_team:
    primary = force_primary_actor();
    first = force_opponent_actor(0);
    second = force_opponent_actor(1);
    if (match_control.session.progress.data.battle_idx < 4)
    {
        actor_transform[(uint32)(second - actor_identity)].pos[0] = (0);
        actor_transform[(uint32)(first - actor_identity)].pos[0] = (0);
        actor_transform[(uint32)(primary - actor_identity)].pos[0] = (0);
        actor_transform[(uint32)(second - actor_identity)].pos[2] = (0);
        actor_transform[(uint32)(first - actor_identity)].pos[2] = (0);
        actor_transform[(uint32)(primary - actor_identity)].pos[2] = (0);
    }
    else
    {
        actor_transform[(uint32)(primary - actor_identity)].pos[0] = ((uint32)-1000);
        actor_transform[(uint32)(primary - actor_identity)].pos[2] = (0);
        actor_transform[(uint32)(second - actor_identity)].pos[0] = (1000);
        actor_transform[(uint32)(first - actor_identity)].pos[0] = (1000);
        actor_transform[(uint32)(second - actor_identity)].pos[2] = (0);
        actor_transform[(uint32)(first - actor_identity)].pos[2] = (0);
    }
    actor_transform[(uint32)(second - actor_identity)].angle[1] = (uint16)0x4000;
    actor_transform[(uint32)(first - actor_identity)].angle[1] = (uint16)0x4000;
    actor_transform[(uint32)(primary - actor_identity)].angle[1] = (uint16)0x4000;
    actor_reset_round(primary, first, 0);
    actor_reset_round(first, primary, 0);
    actor_reset_round(second, primary, 0);
    actor_combat[(uint32)(first - actor_identity)].active = (uint8)0;
    actor_combat[(uint32)(second - actor_identity)].active = (uint8)0;
    actor_combat[(uint32)(first - actor_identity)].col_disabled = (uint8)1;
    actor_combat[(uint32)(second - actor_identity)].col_disabled = (uint8)1;

reset_common:
    val = 2;
    if (match_control.session.mode == 8)
        val = 3;
    actor_update_contact_frame(val);
    camera_init_views(&actor_identity[0], &actor_identity[1]);
    camera_init_intro(0, &actor_identity[0], &actor_identity[1]);
    actor_ai_assign_pads();
    if (match_control.session.mode == 8)
        force_reset_health_gauges();
    else
        hud_reset_health_bars();
    hud_snapshot_round_wins(((sint16)actor_combat[0].win_count), (uint32)(sint16)actor_combat[1].win_count);
    actor_pose_reset_look();
    actor_render_reset_light_pulse();
    round_clear_reset();
    mode = match_control.session.mode;
    if (mode == 7)
    {
        ball_reset_player_control(0);
        ball_reset_player_control(1);
        ball_init_match_round();
        mode = match_control.session.mode;
    }
    if (mode == 5)
        training_init();
    music_play(stage_selection.music, 0);
    return frame_clock_adjust_draw_hold(0);
}

uint32 round_allows_sequence_sound(void)
{
    uint32 mode;
    FUNCTION_MARKER(0x8002BB88, "SLUS_004.02");
    mode = round_state.presentation_phase;
    return mode == 2 || mode == 5 || mode == 0 || mode == 1;
}

static const uint16 round_announcer_sounds[10] = {
    0x8003,
    0x1034,
    0x1035,
    0x1036,
    0x1037,
    0x1038,
    0x1039,
    0x103D,
    0x103E,
    0x103A,
};

uint32 round_play_character_cue(const ACTOR_IDENTITY *actor)
{
    uint32 sound;
    sint32 identity;
    FUNCTION_MARKER(0x800757A8, "SLUS_004.02");
    if ((sint16)actor->variant_key == 34)
        return 1;
    sound = actor->sound_character == 21 ? 0xC64B : 0xC640;
    identity = actor->side;
    sound_play_effect(identity, sound, 0);
    return 0;
}

uint32 round_play_announcer(void)
{
    uint32 mode;
    uint32 round;
    uint32 maximum;
    uint32 sound;
    const ACTOR_IDENTITY *rec;
    uint32 flag;
    uint32 threshold;
    sint32 timer;
    FUNCTION_MARKER(0x8003DA8C, "SLUS_004.02");
    mode = match_control.session.mode;
    if (mode == 5)
    {
        round = round_state.number;
        timer = round_state.sim_tick;
        if (timer == (round == 1 ? 61 : 1))
        {
            flag = match_control.human_enabled[0];
            round_play_character_cue(&actor_identity[flag == 0]);
        }
    }
    else if (mode == 8)
    {
        round = round_state.number;
        timer = round_state.sim_tick;
        if (timer == (round == 1 ? 61 : 1))
        {
            rec = force_primary_actor();
            round_play_character_cue(&actor_identity[(uint32)rec->side]);
        }
    }
    else if (mode != 2 && mode != 4)
    {
        round = round_state.number;
        timer = round_state.sim_tick;
        if (timer == (round == 1 ? 61 : 1))
        {
            maximum = round_state.round_cap;
            round = round_state.number;
            sound = (sint32)round < (sint32)maximum ? 0x103B : 0x103A;
            sound_play_common(sound);
        }
        round = round_state.number;
        timer = round_state.sim_tick;
        if (timer == (round == 1 ? 100 : 40))
        {
            maximum = round_state.round_cap;
            round = round_state.number;
            if ((sint32)round < (sint32)maximum)
            {
                XASSERT(round < sizeof(round_announcer_sounds) / sizeof(round_announcer_sounds[0]));
                sound = round_announcer_sounds[round];
                sound_play_common(sound);
            }
        }
    }
    round = round_state.number;
    timer = round_state.sim_tick;
    threshold = round == 1 ? 150 : 90;
    if ((uint32)timer != threshold)
        return threshold;
    return sound_play_common(0x103C);
}

uint32 round_update_pause_scr(uint32 paused)
{
    uint32 val;
    FUNCTION_MARKER(0x80078008, "SLUS_004.02");
    val = frame_clock.catch_up_frame;
    if (val)
        return val;
    if (round_state.pause.menu_cursor == 255)
    {
        round_state.pause.menu_action = (uint8)0;
        round_state.pause.menu_cursor = (uint8)0;
        round_state.pause.menu_cooldown = (uint8)2;
        sound_stop_unreserved_voices(0);
        sound_play_effect(0, 0x50F4, 0);
    }
    val = round_state.pause.menu_action;
    if (val == 2)
        return movelist_draw_pause(paused);
    if (val == 4)
        return ball_update_pause_prompt(paused);
    return round_update_pause_menu(paused);
}

uint32 round_is_finish_presentation(void)
{
    FUNCTION_MARKER(0x8002BB58, "SLUS_004.02");
    return round_state.presentation_phase - 6 < 2;
}

uint32 round_is_active_presentation(void)
{
    FUNCTION_MARKER(0x8002BB70, "SLUS_004.02");
    return round_state.presentation_phase == 2;
}

#include "multiplayer_state.h"

#if USE_NET
    #include <string.h>
    #include "game_functions.h"
    #include "motion_tables.h"
    #include "hd.h"

// copy scalar spans only, excluding native pointers and pointer alignment gaps
    #define SPAN(type, first, last) (offsetof(type, last) + sizeof(((type *)0)->last) - offsetof(type, first))
    #define SAVE(dst, first) memcpy(dst, &(first), sizeof(dst))
    #define LOAD(first, src) memcpy(&(first), src, sizeof(src))

typedef struct FIGHTER_STATE
{
    ACTOR_IDENTITY identity;
    ACTOR_ROUTING routing;
    ACTOR_TRANSFORM transform;
    ACTOR_HEALTH_STATE health;
    uint8 combat[SPAN(ACTOR_COMBAT_STATE, win_count, movement_heading)];
    uint8 recovery[SPAN(ACTOR_COMBAT_STATE, rotation_ticks, last_motion_action)];
    sint16 movement[8];
    ACTOR_MOTION_CONTROL control;
    uint32 reaction_duration, reaction;
    uint8 transition[SPAN(ACTOR_MOTION_TRANSITION, start_frame, animation_id)];
    uint8 playback[SPAN(ACTOR_MOTION_PLAYBACK, frame, motion_ticks)];
    uint8 blend[SPAN(ACTOR_POSE_BLEND, root_cache, progress)];
    uint16 pose_frame;
    uint8 src_frame, target_frame;
    uint32 animation[5];
    ACTOR_POSE_FRAME_CACHE cache;
    ACTOR_POSE_MATRIX root, world[25], camera[25];
    uint16 attachment[4][4];
    uint32 yaw, pitch;
    uint8 render[SPAN(ACTOR_RENDER_ACTOR, scr, sway_ticks)];
    uint32 hit;
} FIGHTER_STATE;

typedef struct VIEW_STATE
{
    uint8 action[SPAN(CAMERA_STATE, blend_weight, action_owner)];
    uint8 result[SPAN(CAMERA_STATE, result_view_variant, action_angle)];
    uint8 track[SPAN(CAMERA_STATE, track_len, sequence_ticks)];
    uint8 view[SPAN(CAMERA_STATE, return_anchor, intro_sequence)];
    uint32 actor, return_track, anchor, samples;
    CAMERA_HIT_WEIGHT_STATE weights;
} VIEW_STATE;

typedef struct DUEL_WORLD
{
    DUEL_CHECKPOINT header;
    uint32 tick, sampled, index, timer;
    uint32 simulation, effects, ai, random;
    uint16 screen, phase;
    uint8 cursor[2];
    MATCH_CONTROL_STATE match;
    PAD_INPUT_STATE input;
    SCORE_RECORD scores[54];
    STAGE_SELECTION_STATE stage;
    ROUND_STATE round;
    HUD_STATE hud;
    uint32 recording, history_tick;
    STAGE_ACTOR_SAMPLE stage_samples[2][4];
    uint8 stage_view[SPAN(STAGE_SCENE_STATE, prev_camera_yaw, prev_camera_forward)];
    uint8 light[SPAN(ACTOR_RENDER_STATE, light_color, light_pulse_ticks)];
    ACTOR_INPUT_STATE commands;
    ACTOR_POSE_LOOK_STATE look;
    ACTOR_POSE_WORKSPACE pose;
    ACTOR_POSE_DECODE_WORKSPACE decode;
    ACTOR_HIT_RESULT hits[3][2];
    uint8 contacts[SPAN(ACTOR_CONTACT_STATE, pair_zero, transform)];
    FIGHTER_STATE fighters[2];
    VIEW_STATE camera;
    uint8 selection[WORK_SELECTION_STATE_BYTES];
} DUEL_WORLD;

static DUEL_WORLD world;
static sint16 movement[2][8];

static ACTOR_POSE_NODE *pose_node(uint32 side, uint32 idx)
{
    ACTOR_POSE_HIERARCHY *pose = &actor_pose_hierarchy[side];
    return idx ? &pose->node[idx - 1] : &pose->root;
}

static sint32 save_fighter(uint32 i)
{
    FIGHTER_STATE *out = &world.fighters[i];
    const ACTOR_COMBAT_STATE *combat = &actor_combat[i];
    const ACTOR_MOTION_TRANSITION *transition = &actor_motion.transition[i];
    const ACTOR_MOTION_PLAYBACK *play = &actor_motion.playback[i];
    const ACTOR_POSE_BLEND *blend = &actor_pose_blend[i];
    const ACTOR_POSE_SECONDARY *secondary = &actor_pose_secondary[i];
    SAVE(out->render, actor_render_state.actor[i].scr);
    out->identity = actor_identity[i];
    out->routing = actor_routing[i];
    out->transform = actor_transform[i];
    out->health = actor_health[i];
    SAVE(out->combat, combat->win_count);
    SAVE(out->recovery, combat->rotation_ticks);
    if (combat->movement_script_ticks)
    {
        if (!combat->movement_script || combat->movement_script_ticks > 8)
            return 0;
        memcpy(out->movement, combat->movement_script, combat->movement_script_ticks * sizeof(sint16));
    }
    out->control = actor_motion.control[i];
    out->reaction_duration = actor_motion.reaction_duration[i];
    if (transition->damage_resource == actor_motion_special_hit_reaction())
        out->reaction = 1;
    else if (transition->damage_resource)
    {
        uint32 row = motion_reaction_snapshot_index(transition->damage_resource);
        if (row == 0xFFFFFFFFu)
            return 0;
        out->reaction = row + 2;
    }
    SAVE(out->transition, transition->start_frame);
    SAVE(out->playback, play->frame);
    SAVE(out->blend, blend->root_cache);
    out->pose_frame = play->pose_frame;
    out->src_frame = blend->src_frame;
    out->target_frame = blend->target_frame;
    out->animation[0] = transition->animation.val.encoded;
    out->animation[1] = play->pose_animation.val.encoded;
    out->animation[2] = play->animation.val.encoded;
    out->animation[3] = blend->src_animation.val.encoded;
    out->animation[4] = blend->target_animation.val.encoded;
    out->cache = actor_pose_frame_cache[i];
    out->root = actor_pose_root[i];
    for (uint32 j = 0; j < 25; ++j)
    {
        ACTOR_POSE_NODE *node = pose_node(i, j);
        out->world[j] = node->world;
        out->camera[j] = node->camera;
    }
    for (uint32 j = 0; j < 4; ++j)
        SAVE(out->attachment[j], secondary->part[j].rest_rotation);
    out->yaw = secondary->target_yaw;
    out->pitch = secondary->target_pitch;
    for (uint32 j = 0; j < 2; ++j)
        if (actor_contact_state.sel_result[i] == &actor_contact_state.result[i][j])
            out->hit = j + 1;
    return 1;
}

static void load_fighter(uint32 i)
{
    const FIGHTER_STATE *in = &world.fighters[i];
    ACTOR_COMBAT_STATE *combat = &actor_combat[i];
    ACTOR_MOTION_TRANSITION *transition = &actor_motion.transition[i];
    ACTOR_MOTION_PLAYBACK *play = &actor_motion.playback[i];
    ACTOR_POSE_BLEND *blend = &actor_pose_blend[i];
    ACTOR_POSE_SECONDARY *secondary = &actor_pose_secondary[i];
    LOAD(actor_render_state.actor[i].scr, in->render);
    actor_identity[i] = in->identity;
    actor_routing[i] = in->routing;
    actor_transform[i] = in->transform;
    actor_health[i] = in->health;
    LOAD(combat->win_count, in->combat);
    LOAD(combat->rotation_ticks, in->recovery);
    memcpy(movement[i], in->movement, sizeof(movement[i]));
    combat->movement_script = combat->movement_script_ticks ? movement[i] : NULL;
    actor_motion.control[i] = in->control;
    actor_motion.reaction_duration[i] = in->reaction_duration;
    LOAD(transition->start_frame, in->transition);
    transition->damage_resource = !in->reaction ? NULL : in->reaction == 1 ? actor_motion_special_hit_reaction() : motion_reaction_snapshot_row(in->reaction - 2);
    LOAD(play->frame, in->playback);
    LOAD(blend->root_cache, in->blend);
    play->pose_frame = in->pose_frame;
    blend->src_frame = in->src_frame;
    blend->target_frame = in->target_frame;
    transition->animation = (ACTOR_ANIMATION_REFERENCE){{in->animation[0]}};
    play->pose_animation = (ACTOR_ANIMATION_REFERENCE){{in->animation[1]}};
    play->animation = (ACTOR_ANIMATION_REFERENCE){{in->animation[2]}};
    blend->src_animation = (ACTOR_ANIMATION_REFERENCE){{in->animation[3]}};
    blend->target_animation = (ACTOR_ANIMATION_REFERENCE){{in->animation[4]}};
    actor_pose_frame_cache[i] = in->cache;
    actor_pose_root[i] = in->root;
    for (uint32 j = 0; j < 25; ++j)
    {
        ACTOR_POSE_NODE *node = pose_node(i, j);
        node->world = in->world[j];
        node->camera = in->camera[j];
    }
    for (uint32 j = 0; j < 4; ++j)
        LOAD(secondary->part[j].rest_rotation, in->attachment[j]);
    secondary->target_yaw = in->yaw;
    secondary->target_pitch = in->pitch;
    actor_contact_state.sel_result[i] = in->hit ? &actor_contact_state.result[i][in->hit - 1] : NULL;
}

static sint32 save_camera(void)
{
    VIEW_STATE *out = &world.camera;
    SAVE(out->action, camera_state.blend_weight);
    SAVE(out->result, camera_state.result_view_variant);
    SAVE(out->track, camera_state.track_len);
    SAVE(out->view, camera_state.return_anchor);
    out->anchor = camera_state.return_anchor_extra;
    out->weights = camera_hit_weights;
    for (uint32 i = 0; i < 2; ++i)
        if (camera_state.result_actor == &actor_identity[i])
            out->actor = i + 1;
    for (uint32 i = 0; camera_return_by_index(i); ++i)
        if (camera_state.return_track == camera_return_by_index(i))
            out->return_track = i + 1;
    if (camera_state.track_samples.words)
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        size_t offset = (size_t)camera_state.track_samples.words - (size_t)storage.data;
        if (offset >= storage.size)
            return 0;
        out->samples = (uint32)offset + 1;
    }
    return 1;
}

static void load_camera(void)
{
    const VIEW_STATE *in = &world.camera;
    LOAD(camera_state.blend_weight, in->action);
    LOAD(camera_state.result_view_variant, in->result);
    LOAD(camera_state.track_len, in->track);
    LOAD(camera_state.return_anchor, in->view);
    camera_state.return_anchor_extra = in->anchor;
    camera_hit_weights = in->weights;
    camera_state.result_actor = in->actor ? &actor_identity[in->actor - 1] : NULL;
    camera_state.return_track = in->return_track ? camera_return_by_index(in->return_track - 1) : NULL;
    camera_state.track_samples = (POSE_CHANNEL_INPUT){0};
    if (in->samples)
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        uint32 offset = in->samples - 1;
        camera_state.track_samples.words = (const POSE_COMPRESSED_WORD *)(storage.data + offset);
        camera_state.track_samples.count = (storage.size - offset) / sizeof(POSE_COMPRESSED_WORD);
    }
}

sint32 duel_snapshot_available(void)
{
    return (game_flow.scr == 8 && game_flow.phase == 8) || (game_flow.scr == 10 && game_flow.phase == 2);
}

const uint8 *duel_snapshot_capture(const DUEL_CHECKPOINT *header, uint32 *size)
{
    memset(&world, 0, sizeof(world));
    world.header = *header;
    world.tick = frame_clock.tick;
    world.sampled = frame_clock.sampled_tick;
    world.index = frame_clock.i;
    world.timer = game_flow.timer;
    world.simulation = simulation_random_seed;
    world.effects = effect_random_seed;
    world.ai = ai_random_seed;
    // sdk libc2 random state shared by combat and camera
    world.random = r_u32(0xA0009010u);
    world.screen = game_flow.scr;
    world.phase = game_flow.phase;
    SAVE(world.cursor, game_settings.cursor);
    world.match = match_control;
    world.input = pad_input;
    SAVE(world.scores, score_recs);
    world.stage = stage_selection;
    if (game_flow.scr == 10)
        memcpy(world.selection, work_resource_scene_views().selection, sizeof(world.selection));
    else
    {
        world.round = round_state;
        world.hud = hud_state;
        world.recording = replay_control.mode == 7;
        world.history_tick = stage_scene.history_tick;
        SAVE(world.stage_samples, stage_scene.actor_history);
        SAVE(world.stage_view, stage_scene.prev_camera_yaw);
        SAVE(world.light, actor_render_state.light_color);
        world.commands = actor_input_state;
        world.look = actor_pose_look;
        world.pose = actor_pose_workspace;
        world.decode = actor_pose_decode_workspace;
        SAVE(world.hits, actor_contact_state.result);
        SAVE(world.contacts, actor_contact_state.pair_zero);
        if (!save_fighter(0) || !save_fighter(1) || !save_camera())
            return NULL;
    }
    *size = sizeof(world);
    return (const uint8 *)&world;
}

static sint32 valid_fighter(uint32 i)
{
    const FIGHTER_STATE *in = &world.fighters[i];
    const ACTOR_INPUT_HISTORY *history = &world.commands.history[i];
    ACTOR_COMBAT_STATE combat = {0};
    LOAD(combat.win_count, in->combat);
    if (combat.movement_script_ticks > 8 || combat.ai_enabled || in->hit > 2 || in->identity.side != i || in->identity.opponent_slot > 1)
        return 0;
    const ACTOR_ROUTING *routing = &in->routing;
    if (routing->default_peer > 2 || routing->flagged_peer > 2 || routing->reaction_peer > 2 || routing->connected_peer > 2 || routing->opponent_slot > 2)
        return 0;
    uint32 sequence = in->render[offsetof(ACTOR_RENDER_ACTOR, sequence_state) - offsetof(ACTOR_RENDER_ACTOR, scr)];
    uint32 frame = in->render[offsetof(ACTOR_RENDER_ACTOR, sequence_frame) - offsetof(ACTOR_RENDER_ACTOR, scr)];
    if (frame >= (sequence ? 40u : 20u))
        return 0;
    if (in->reaction > 1 && !motion_reaction_snapshot_row(in->reaction - 2))
        return 0;
    if (world.commands.samples[i].cursor >= 60 || history->count + 1 > 10 || history->cursor + 1 > 11)
        return 0;
    if (world.match.sel_character[i] >= 22 || world.match.sel_costume[i] >= 4 || world.match.ai_enabled[i] || !world.match.human_enabled[i])
        return 0;
    return in->identity.character == world.match.sel_character[i] && in->identity.variant_key == world.match.sel_character[i] * 4u + world.match.sel_costume[i];
}

sint32 duel_snapshot_stage(const uint8 *data, uint32 size)
{
    if (size != sizeof(world))
        return 0;
    memcpy(&world, data, size);
    if (world.match.session.mode != 1 || world.match.primary_player > 1 || world.match.secondary_player > 1 || world.match.session.options.data.pause_enabled)
        return 0;
    if (world.screen == 10 && world.phase == 2)
        return selection_validate_snapshot(world.selection);
    if (world.screen != 8 || world.phase != 8 || world.recording > 1 || world.round.phase > 9 || world.round.pause.menu_action || world.match.session.winner > 1)
        return 0;
    if (world.camera.actor > 2 || world.camera.return_track > 6 || world.camera.samples >= work_resource_storage_input().size)
        return 0;
    uint32 key = world.match.session.variant.result.stage_key.word;
    if (key >= 88)
        return 0;
    const ACTOR_CHARACTER_RECORD *desc = actor_lookup_character_rec(key);
    if (world.stage.stage != desc->stage || world.stage.music != desc->music)
        return 0;
    return valid_fighter(0) && valid_fighter(1);
}

// references must belong to the two locally loaded motion directories
static sint32 valid_animations(void)
{
    uint32 found = 0;
    for (uint32 side = 0; side < 2; ++side)
    {
        if (world.fighters[side].identity.model != actor_identity[side].model || world.fighters[side].identity.motion_character != actor_identity[side].motion_character)
            return 0;
        ACTOR_MOTION_SECTION_VIEW table = actor_motion_get_table(side);
        if (table.input.size < ACTOR_ANIMATION_DIRECTORY_COUNT * sizeof(uint32))
            return 0;
        for (uint32 key = 0; key < ACTOR_ANIMATION_DIRECTORY_COUNT; ++key)
        {
            uint32 id = motion_animation_table_entry(table, key);
            for (uint32 i = 0; i < 2; ++i)
                for (uint32 j = 0; j < 5; ++j)
                    if (!world.fighters[i].animation[j] || world.fighters[i].animation[j] == id)
                        found |= 1u << (5 * i + j);
        }
    }
    return found == 1023;
}

void duel_snapshot_clear_effects(void)
{
    pad_reset_rumble_events();
    sound_stop_unreserved_voices(1);
    if (game_flow.scr == 8)
    {
        particles_clear();
        ground_effects_reset();
        camera_stop_shake();
        attack_history_reset();
        if (world.recording)
            replay_reset_control(2);
        else
            replay_control.mode = 5;
    }
    hd_reseed_snapshots();
}

// run only the stock resource loader before committing the completed tick
sint32 duel_snapshot_load(void)
{
    if (game_flow.scr == 7 || game_flow.scr == 1)
        return 0;
    if (world.screen == 10)
    {
        if (game_flow.scr == 8 && game_flow.phase == 0)
            return 0;
        if (game_flow.scr != 10)
            return -1;
        if (game_flow.phase != 2)
            return 0;
        memcpy(work_resource_scene_views().selection, world.selection, sizeof(world.selection));
    }
    else
    {
        if (game_flow.scr != 8)
            return -1;
        if (game_flow.phase == 0)
        {
            // only asset selectors are needed before the commit
            memcpy(match_control.sel_character, world.match.sel_character, sizeof(match_control.sel_character));
            memcpy(match_control.sel_costume, world.match.sel_costume, sizeof(match_control.sel_costume));
            stage_selection = world.stage;
            game_flow.phase = 3;
            game_flow.timer = frame_clock.sampled_tick - 60;
            frame_clock_set_manual(1);
            return 0;
        }
        if (game_flow.phase != 8)
            return 0;
        if (!valid_animations())
            return -1;
        round_state = world.round;
        hud_state = world.hud;
        stage_scene.history_tick = world.history_tick;
        LOAD(stage_scene.actor_history, world.stage_samples);
        LOAD(stage_scene.prev_camera_yaw, world.stage_view);
        LOAD(actor_render_state.light_color, world.light);
        actor_input_state = world.commands;
        actor_pose_look = world.look;
        actor_pose_workspace = world.pose;
        actor_pose_decode_workspace = world.decode;
        LOAD(actor_contact_state.result, world.hits);
        LOAD(actor_contact_state.pair_zero, world.contacts);
        load_fighter(0);
        load_fighter(1);
        load_camera();
    }
    game_flow.timer = world.timer;
    frame_clock.tick = world.tick;
    frame_clock.sampled_tick = world.sampled;
    frame_clock.i = world.index;
    match_control = world.match;
    stage_selection = world.stage;
    LOAD(game_settings.cursor, world.cursor);
    LOAD(score_recs, world.scores);
    pad_input = world.input;
    simulation_random_seed = world.simulation;
    effect_random_seed = world.effects;
    ai_random_seed = world.ai;
    srandPSX(world.random);
    duel_snapshot_clear_effects();
    return 1;
}

#endif

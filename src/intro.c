#include <stdlib.h>
#include <string.h>

#include "render_scratch.h"
#include "game_functions.h"
#include "frontend_assets.h"
#include "psx_gpu.h"

static void intro_showcase_update_camera(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 incoming_result)
{
    FUNCTION_MARKER(0x800D41A4, "SLUS_004.02-BNS-logical-07");
    camera_update(actor, opponent, &round_state.presentation_phase, incoming_result);
}

static uint32 intro_floor_camera_focus(uint32 *point)
{
    uint32 pitch, height, mag, idx, c, s, product, radial, len;
    uint32 angle, scaled, x, z, sector, quadrant, flip, offset, step, origin, result;
    FUNCTION_MARKER(0x800D45C0, "SLUS_004.02-BNS-logical-07");
    pitch = (camera_state.transform.data.pitch);
    height = (camera_state.transform.data.pos.y);
    idx = ((pitch + 239) & 0xFFF) * 2;
    c = rcos((idx) >> 1);
    mag = (sint32)height < 0 ? 0 - height : height;
    product = mag * c;
    s = rsin((idx) >> 1);
    radial = camera_divide(product, s);
    len = geometry_gte_sq_root(radial * radial + height * height);
    product = len * 184;
    angle = (camera_state.transform.data.yaw);
    idx = ((angle + 1024) & 0xFFF) * 2;
    scaled = (((sint64)(sint32)product * 0x07A44C6B) >> 36);
    c = rcos((idx) >> 1);
    s = rsin((idx) >> 1);
    scaled -= (uint32)((sint32)product >> 31);
    origin = (camera_state.transform.data.pos.x);
    x = origin + camera_divide(radial * c, 4096);
    sector = (angle + 1536) & 0xFFF;
    origin = (camera_state.transform.data.pos.z);
    z = origin + camera_divide(radial * s, 4096);
    quadrant = sector >> 10;
    flip = (sector >> 9) & 1;
    offset = ((uint32)-1230 - height) * 6;
    if ((sint32)offset >= 9001)
        offset = 9000;
    if (quadrant == 0 || quadrant == 2) {
        step = camera_divide(scaled * s, 4096);
        if (flip)
            x -= step;
        else
            x += step;
        origin = (camera_state.transform.data.pos.x);
        if (quadrant == 0)
            x = x - 900 + offset;
        else
            x = x + 900 - offset;
        step = camera_divide(s * (x - origin), c);
        result = (camera_state.transform.data.pos.z);
        z = step + result;
    } else {
        step = camera_divide(scaled * c, 4096);
        if (flip)
            z += step;
        else
            z -= step;
        origin = (camera_state.transform.data.pos.z);
        if (quadrant == 1)
            z = z - 900 + offset;
        else
            z = z + 900 - offset;
        step = camera_divide(c * (z - origin), s);
        result = (camera_state.transform.data.pos.x);
        x = step + result;
    }
    point[0] = x;
    point[2] = z;
    return result;
}

static uint32 intro_match_selection_variant(uint32 mode)
{
    FUNCTION_MARKER(0x800D2FC4, "SLUS_004.02-BNS-logical-07");
    switch (mode) {
    case 0: case 1: case 2: case 3: case 4: case 6:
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

static uint32 intro_select_demo_fighters(void)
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

    FUNCTION_MARKER(0x800D302C, "SLUS_004.02-BNS-logical-07");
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

enum { INTRO_FLOOR_SPLIT_DISTANCE = 400 };

static void intro_floor_init_grid(void);

typedef struct INTRO_SHOWCASE_COMMAND
{
    sint16 time;
    sint16 command;
    sint16 argument[3];
} INTRO_SHOWCASE_COMMAND;

typedef char INTRO_SHOWCASE_COMMAND_LAYOUT[(sizeof(INTRO_SHOWCASE_COMMAND) == 10 &&
    offsetof(INTRO_SHOWCASE_COMMAND, command) == 2 &&
    offsetof(INTRO_SHOWCASE_COMMAND, argument) == 4) ? 1 : -1];

static const INTRO_SHOWCASE_COMMAND intro_scripts[3][45] = {
    {
        { 0, 2, { 3438, 0, 249 } },
        { 250, 2, { 3439, 0, 249 } },
        { 500, 2, { 3440, 0, 249 } },
        { 761, 0, { 3, 0, 0 } },
        { 768, 2, { 3442, 0, 105 } },
        { 768, 3, { 3441, 0, 105 } },
        { 874, 0, { 12, 0, 0 } },
        { 881, 2, { 3443, 4, 249 } },
        { 1127, 2, { 3444, 0, 240 } },
        { 1342, 1, { 10, 0, 0 } },
        { 1360, 0, { 1, 0, 0 } },
        { 1367, 2, { 3446, 0, 163 } },
        { 1367, 3, { 3445, 0, 163 } },
        { 1531, 0, { 14, 0, 0 } },
        { 1538, 2, { 3447, 0, 190 } },
        { 1729, 2, { 3448, 0, 132 } },
        { 1853, 1, { 8, 0, 0 } },
        { 1862, 3, { 3449, 6, 244 } },
        { 2094, 0, { 4, 0, 0 } },
        { 2101, 2, { 3450, 0, 46 } },
        { 2141, 1, { 2, 0, 0 } },
        { 2148, 3, { 3451, 0, 65 } },
        { 2214, 2, { 3450, 47, 108 } },
        { 2276, 3, { 3451, 66, 98 } },
        { 2309, 2, { 3450, 115, 165 } },
        { 2360, 3, { 3451, 100, 141 } },
        { 2402, 2, { 3450, 166, 216 } },
        { 2453, 3, { 3451, 142, 235 } },
        { 2547, 2, { 3452, 0, 125 } },
        { 2666, 1, { 18, 0, 0 } },
        { 2673, 3, { 3453, 0, 98 } },
        { 2765, 0, { 16, 0, 0 } },
        { 2772, 2, { 3454, 0, 119 } },
        { 2892, 3, { 3453, 0, 98 } },
        { 2991, 2, { 3454, 120, 255 } },
        { 3127, 2, { 3455, 0, 25 } },
        { 3146, 1, { 6, 0, 0 } },
        { 3153, 0, { 5, 0, 0 } },
        { 3160, 2, { 3457, 17, 230 } },
        { 3160, 3, { 3456, 17, 230 } },
        { 3367, 0, { 18, 0, 0 } },
        { 3374, 2, { 3458, 0, 79 } },
        { 3454, 2, { 3459, 0, 116 } },
        { 3510, 5, { 8, 0, 0 } },
        { 3542, -1, { 0, 0, 0 } }
    },
    {
        { 0, 2, { 3438, 0, 249 } },
        { 250, 2, { 3439, 0, 249 } },
        { 500, 2, { 3440, 0, 249 } },
        { 761, 0, { 2, 0, 0 } },
        { 768, 2, { 3442, 0, 105 } },
        { 768, 3, { 3441, 0, 105 } },
        { 874, 0, { 13, 0, 0 } },
        { 881, 2, { 3443, 4, 249 } },
        { 1127, 2, { 3444, 0, 240 } },
        { 1342, 1, { 11, 0, 0 } },
        { 1360, 0, { 0, 0, 0 } },
        { 1367, 2, { 3446, 0, 163 } },
        { 1367, 3, { 3445, 0, 163 } },
        { 1531, 0, { 15, 0, 0 } },
        { 1538, 2, { 3447, 0, 190 } },
        { 1729, 2, { 3448, 0, 132 } },
        { 1853, 1, { 9, 0, 0 } },
        { 1862, 3, { 3449, 6, 244 } },
        { 2094, 0, { 5, 0, 0 } },
        { 2101, 2, { 3450, 0, 46 } },
        { 2141, 1, { 3, 0, 0 } },
        { 2148, 3, { 3451, 0, 65 } },
        { 2214, 2, { 3450, 47, 108 } },
        { 2276, 3, { 3451, 66, 98 } },
        { 2309, 2, { 3450, 115, 165 } },
        { 2360, 3, { 3451, 100, 141 } },
        { 2402, 2, { 3450, 166, 216 } },
        { 2453, 3, { 3451, 142, 235 } },
        { 2547, 2, { 3452, 0, 125 } },
        { 2666, 1, { 19, 0, 0 } },
        { 2673, 3, { 3453, 0, 98 } },
        { 2765, 0, { 17, 0, 0 } },
        { 2772, 2, { 3454, 0, 119 } },
        { 2892, 3, { 3453, 0, 98 } },
        { 2991, 2, { 3454, 120, 255 } },
        { 3127, 2, { 3455, 0, 25 } },
        { 3146, 1, { 7, 0, 0 } },
        { 3153, 0, { 4, 0, 0 } },
        { 3160, 2, { 3457, 17, 230 } },
        { 3160, 3, { 3456, 17, 230 } },
        { 3367, 0, { 19, 0, 0 } },
        { 3374, 2, { 3458, 0, 79 } },
        { 3454, 2, { 3459, 0, 116 } },
        { 3510, 5, { 8, 0, 0 } },
        { 3542, -1, { 0, 0, 0 } }
    },
    {
        { 0, 2, { 3438, 0, 249 } },
        { 250, 2, { 3439, 0, 249 } },
        { 500, 2, { 3440, 0, 249 } },
        { 761, 0, { 40, 0, 0 } },
        { 768, 2, { 3442, 0, 105 } },
        { 768, 3, { 3441, 0, 105 } },
        { 874, 0, { 22, 0, 0 } },
        { 881, 2, { 3443, 4, 249 } },
        { 1127, 2, { 3444, 0, 240 } },
        { 1342, 1, { 36, 0, 0 } },
        { 1360, 0, { 31, 0, 0 } },
        { 1367, 2, { 3446, 0, 163 } },
        { 1367, 3, { 3445, 0, 163 } },
        { 1531, 0, { 38, 0, 0 } },
        { 1538, 2, { 3447, 0, 190 } },
        { 1729, 2, { 3448, 0, 132 } },
        { 1853, 1, { 44, 0, 0 } },
        { 1862, 3, { 3449, 6, 244 } },
        { 2094, 0, { 20, 0, 0 } },
        { 2101, 2, { 3450, 0, 46 } },
        { 2141, 1, { 25, 0, 0 } },
        { 2148, 3, { 3451, 0, 65 } },
        { 2214, 2, { 3450, 47, 108 } },
        { 2276, 3, { 3451, 66, 98 } },
        { 2309, 2, { 3450, 115, 165 } },
        { 2360, 3, { 3451, 100, 141 } },
        { 2402, 2, { 3450, 166, 216 } },
        { 2453, 3, { 3451, 142, 235 } },
        { 2547, 2, { 3452, 0, 125 } },
        { 2666, 1, { 26, 0, 0 } },
        { 2673, 3, { 3453, 0, 98 } },
        { 2765, 0, { 37, 0, 0 } },
        { 2772, 2, { 3454, 0, 119 } },
        { 2892, 3, { 3453, 0, 98 } },
        { 2991, 2, { 3454, 120, 255 } },
        { 3127, 2, { 3455, 0, 25 } },
        { 3146, 1, { 34, 0, 0 } },
        { 3153, 0, { 21, 0, 0 } },
        { 3160, 2, { 3457, 17, 230 } },
        { 3160, 3, { 3456, 17, 230 } },
        { 3367, 0, { 39, 0, 0 } },
        { 3374, 2, { 3458, 0, 79 } },
        { 3454, 2, { 3459, 0, 116 } },
        { 3510, 5, { 8, 0, 0 } },
        { 3542, -1, { 0, 0, 0 } }
    }
};

static const sint8 intro_model_maps[135] = {
    3, 6, 0, 4, 9, 12, 1, -1, 8, -1, 5, -1, 2, -1, 7,
    -1, 11, -1, 10, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    6, 3, 4, 0, 12, 9, -1, 1, -1, 8, -1, 5, -1, 2, -1,
    7, -1, 11, -1, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, 13, 7, 3, 1, -1, 9, 14, -1, -1, -1,
    0, 5, -1, -1, 12, -1, 4, 11, 6, 10, 2, -1, -1, -1, 8
};

static const uint8 intro_auxiliary_members[3] = { 26, 26, 30 };

typedef struct INTRO_SHOWCASE_ACTOR
{
    uint16 model;
    uint16 state;
    uint16 action;
    uint16 end_frame;
    uint16 frame;
    RESOURCE_ARCHIVE_SECTION texs;
    ACTOR_MODEL_RESOURCE_SOURCE model_resource;
    ACTOR_AUX_RESOURCE_SOURCE extra_resource;
} INTRO_SHOWCASE_ACTOR;

typedef struct INTRO_SHOWCASE_STATE
{
    const INTRO_SHOWCASE_COMMAND *script_cursor;
    uint32 draw_flags;
    uint32 phase;
    uint32 tick;
    uint32 control_flags;
    uint32 fade_enabled;
    uint32 fade_level;
    uint32 fade_step;
    uint32 camera_complete;
    const sint8 *model_map;
    uint8 selection;
    INTRO_SHOWCASE_ACTOR actor[2];
} INTRO_SHOWCASE_STATE;

static INTRO_SHOWCASE_STATE intro_showcase;

static uint32 intro_showcase_begin(void);
static uint32 intro_showcase_get_resources(const ACTOR_IDENTITY *actor, RESOURCE_ARCHIVE_SECTION *texture_output, ACTOR_MODEL_RESOURCE_SOURCE *second_output, ACTOR_AUX_RESOURCE_SOURCE *third_output);

static uint32 intro_showcase_update(void)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    ACTOR_ANIMATION_RECORD *animation_rec;
    RESOURCE_ARCHIVE_SECTION tex_src;
    uint32 phase, val, second_val, selection, idx, physical_side, command;
    const INTRO_SHOWCASE_COMMAND *script;
    uint32 model, action, saved_flag, paused, first_resource, second_resource;
    ACTOR_MODEL_RESOURCE_SOURCE second_model, other_model;
    ACTOR_AUX_RESOURCE_SOURCE third_resource, other_third;
    uint32 result = 0;
    uint32 *ordering;
    uint32 packet, level, timer;
    sint32 next_time;
    INTRO_SHOWCASE_ACTOR *actor_control;
    FUNCTION_MARKER(0x800D3748, "SLUS_004.02-BNS-logical-07");
    attack_history_stop();
    phase = intro_showcase.phase;
    switch (phase) {
    case 0:
        frame_clock_adjust_draw_hold(1);
        actor_pose_reset_blend(&actor_identity[0]);
        actor_pose_reset_blend(&actor_identity[1]);
        actor_reset_round(&actor_identity[0], &actor_identity[1], 1);
        actor_reset_round(&actor_identity[1], &actor_identity[0], 1);
        selection = (sint8)intro_showcase.selection;
        stage_selection.stage = 4;
        intro_showcase.script_cursor = intro_scripts[selection];
        for (idx = 0; idx < 2; ++idx) {
            actor_control = &intro_showcase.actor[idx];
            actor_control->state = (uint16)0;
            actor_control->frame = (uint16)0;
            if (selection == 0)
                actor_control->model = (uint16)(idx ? 0 : 12);
            else if (selection == 1)
                actor_control->model = (uint16)(idx ? 1 : 13);
            else if (selection == 2)
                actor_control->model = (uint16)(idx ? 30 : 23);
            actor_control->action = (uint16)0;
        }
        actor_set_model(&actor_identity[0], ((sint16)intro_showcase.actor[0].model));
        actor_set_model(&actor_identity[1], ((sint16)intro_showcase.actor[1].model));
        val = ((sint16)actor_identity[0].variant_key / 4);
        second_val = ((sint16)actor_identity[1].variant_key / 4);
        actor_identity[0].character = (uint16)val;
        actor_identity[1].character = (uint16)second_val;
        camera_init_stage_shear(stage_selection.stage);
        resource_cache_invalidate(31);
        resource_cache_set_requested(stage_selection.stage, 0xFFFFFFFE, 0xFFFFFFFE);
        stage_scene_init_instances(stage_selection.stage, 1);
        stage_scene_select_renderer(((sint16)stage_selection.stage));
        resource_cache_changed(16, 1);
        {
            RESOURCE_ARCHIVE_SECTION texs[2];

            ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
            uint32 offset = 0x800CB0F4u - storage.address;

            XASSERT(storage.data != NULL && offset <= storage.size && 29976u <= storage.size - offset);
            resource_archive_sections(0x800CB0F4, 29976, storage.data + offset, texs, 2);
            val = texs[0].address;
            particles_upload_actor_texs(0, 9, texs[0]);
            val = texs[1].address;
            particles_upload_actor_texs(1, 4, texs[1]);
        }
        particles_init(&actor_identity[0], &actor_identity[1]);
        intro_showcase_get_resources(&actor_identity[0], &tex_src, &second_model, &third_resource);
        actor_render_load_resources(&actor_identity[0], tex_src, second_model, third_resource);
        actor_setup_noop();
        intro_showcase_get_resources(&actor_identity[1], &tex_src, &other_model, &other_third);
        actor_render_load_resources(&actor_identity[1], tex_src, other_model, other_third);
        actor_setup_noop();
        actor_render_init(&actor_identity[0], second_model.recs, third_resource.resource);
        actor_render_init(&actor_identity[1], other_model.recs, other_third.resource);
        lookup_reference = actor_get_animation(&actor_identity[0], intro_showcase.actor[0].action);
        val = actor_motion_animation_identity(&lookup_reference);
        selection = (sint16)intro_showcase.actor[1].action;
        actor_motion.playback[0].animation = lookup_reference;
        actor_motion.playback[0].pose_animation = lookup_reference;
        lookup_reference = actor_get_animation(&actor_identity[1], selection);
        val = actor_motion_animation_identity(&lookup_reference);
        actor_transform[0].angle[1] = (uint16)0x4000;
        actor_transform[1].angle[1] = (uint16)0x4000;
        first_resource = actor_transform[0].angle[1];
        second_resource = actor_transform[1].angle[1];
        actor_motion.playback[1].animation = lookup_reference;
        actor_motion.playback[1].pose_animation = lookup_reference;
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
        actor_transform[0].facing[0].heading = (uint16)first_resource;
        actor_transform[1].facing[0].heading = (uint16)second_resource;
        stage_scene_reset_view_yaw();
        round_state.presentation_phase = (0);
        intro_showcase_update_camera(&actor_identity[0], &actor_identity[1], 2);
        camera_reset();
        camera_init_view_cycle(&actor_identity[0], &actor_identity[1]);
        camera_init_views(&actor_identity[0], &actor_identity[1]);
        // Mode 1 replaces both incoming selectors before use
        camera_update_sequence(1, 43, 0);
        intro_showcase.camera_complete = (0);
        particles_clear();
        ground_effects_reset();
        val = stage_selection.stage;
        actor_combat[1].active = (uint8)1;
        actor_combat[0].active = (uint8)1;
        actor_render_init_lighting(val);
        replay_reset_control(0);
        replay_reset_control(1);
        replay_reset_control(2);
        music_play(0, 0);
        val = intro_showcase.phase;
        intro_showcase.tick = (4);
        intro_showcase.phase = (val + 1);
        frame_clock_adjust_draw_hold(0);
        return 0;
    case 1:
        if (!media_poll_init()) {
            val = intro_showcase.tick - 1;
            intro_showcase.tick = (val);
            if ((sint32)val < 0) {
                // Mode 0 never consumes the incoming selectors
                val = camera_update_sequence(0, 0, 0);
                phase = intro_showcase.phase;
                intro_showcase.camera_complete = (val);
                intro_showcase.tick = (0);
                intro_showcase.phase = (phase + 1);
            }
        }
        return 0;
    case 2:
        break;
    default:
        return 1;
    }
    script = intro_showcase.script_cursor;
    next_time = script->time;
    timer = intro_showcase.tick;
    if ((sint32)timer >= next_time) {
        for (;;) {
            script = intro_showcase.script_cursor;
            command = script->command;
            if (command == 0xFFFFFFFF) {
                result = 1;
                break;
            }
            switch (command) {
            case 0:
            case 1:
                actor_control = &intro_showcase.actor[command ? 1 : 0];
                physical_side = command ? 1 : 0;
                script = intro_showcase.script_cursor;
                val = (sint16)actor_control->model;
                model = script->argument[0];
                if (val != model) {
                    ACTOR_IDENTITY *model_actor = &actor_identity[physical_side];
                    actor_set_model(model_actor, model);
                    model_actor->character = (uint16)((sint16)model_actor->variant_key / 4);
                    actor_control->frame = (uint16)2;
                    actor_control->state = (uint16)2;
                    script = intro_showcase.script_cursor;
                }
                actor_control->model = ((uint16)script->argument[0]);
                break;
            case 2:
            case 3:
                actor_control = &intro_showcase.actor[command == 3 ? 1 : 0];
                physical_side = command == 3 ? 1 : 0;
                script = intro_showcase.script_cursor;
                val = (sint16)actor_control->action;
                action = script->argument[0];
                if (val != action) {
                    lookup_reference = actor_get_animation(&actor_identity[physical_side], action);
                    val = actor_motion_animation_identity(&lookup_reference);
                    actor_motion.playback[physical_side].animation = lookup_reference;
                    actor_motion.playback[physical_side].pose_animation = lookup_reference;
                }
                script = intro_showcase.script_cursor;
                actor_control->action = ((uint16)script->argument[0]);
                actor_control->frame = ((uint16)script->argument[1]);
                val = (uint16)script->argument[2];
                actor_control->state = (uint16)1;
                actor_control->end_frame = (uint16)val;
                break;
            case 5:
                script = intro_showcase.script_cursor;
                intro_showcase.fade_level = (0);
                intro_showcase.fade_enabled = (1);
                intro_showcase.fade_step = ((uint32)script->argument[0]);
                break;
            default:
                break;
            }
            script = intro_showcase.script_cursor;
            timer = intro_showcase.tick;
            next_time = script[1].time;
            intro_showcase.script_cursor = script + 1;
            if ((sint32)timer < next_time)
                break;
        }
    }
    stage_scene_draw_frame(&actor_identity[0], &actor_identity[1]);
    stage_scene_draw_objects();
    actor_render_select_light_color(stage_selection.stage);
    actor_contact_update_body_radii(&actor_identity[0]);
    actor_render_advance_light_pulse();
    camera_publish_render_matrices();
    actor_render_advance_dither();
    for (idx = 0; idx < 2; ++idx) {
        physical_side = idx;
        actor_control = &intro_showcase.actor[idx];
        switch ((uint32)(sint16)actor_control->state) {
        case 1:
            val = actor_control->frame;
            animation_rec = actor_motion_animation_rec(&actor_motion.playback[physical_side].animation);
            actor_motion.playback[physical_side].frame = (uint16)(val + 1);
            actor_motion.playback[physical_side].pose_frame = (uint16)(val + 1);
            saved_flag = animation_record_field(animation_rec, flags);
            animation_record_field(animation_rec, flags) = saved_flag & 0xBFFFFFFF;
            actor_update_animation_events(&actor_identity[0]);
            actor_update_animation_events(&actor_identity[1]);
            actor_pose_decode_workspace.skip_blend_once = 1;
            actor_render_update_frame(&actor_identity[physical_side], (physical_side != 0 ? REPLAY_TRACK_OTHER : REPLAY_TRACK_FIRST));
            animation_rec = actor_motion_animation_rec(&actor_motion.playback[physical_side].animation);
            paused = intro_showcase.control_flags & 1;
            val = animation_record_field(animation_rec, flags);
            animation_record_field(animation_rec, flags) = (val & 0xBFFFFFFF) | (saved_flag & 0x40000000);
            if (!paused)
                actor_control->frame = (uint16)(actor_control->frame + 1);
            val = (sint16)actor_control->frame;
            if ((sint16)actor_control->end_frame < (sint32)val)
                actor_control->state = (uint16)0;
            break;
        case 2:
            val = actor_control->frame - 1;
            actor_control->frame = (uint16)val;
            if (val & 0x8000)
                actor_control->state = (uint16)3;
            break;
        case 3:
            actor_control->state = (uint16)4;
            break;
        case 4:
            frame_clock_set_manual(1);
            frame_clock_adjust_draw_hold(1);
            intro_showcase_get_resources(&actor_identity[physical_side], &actor_control->texs, &actor_control->model_resource,
                &actor_control->extra_resource);
            frame_clock_adjust_draw_hold(0);
            frame_clock_set_manual(0);
            actor_control->state = (uint16)5;
            break;
        case 5:
            frame_clock_set_manual(1);
            frame_clock_adjust_draw_hold(1);
            tex_src = actor_control->texs;
            second_model = actor_control->model_resource;
            third_resource = actor_control->extra_resource;
            actor_render_load_resources(&actor_identity[physical_side], tex_src, second_model, third_resource);
            actor_setup_noop();
            frame_clock_adjust_draw_hold(0);
            frame_clock_set_manual(0);
            if (!(intro_showcase.control_flags & 1))
                actor_control->state = (uint16)6;
            break;
        case 6:
            frame_clock_set_manual(1);
            frame_clock_adjust_draw_hold(1);
            second_model = actor_control->model_resource;
            third_resource = actor_control->extra_resource;
            actor_render_init(&actor_identity[physical_side], second_model.recs, third_resource.resource);
            frame_clock_adjust_draw_hold(0);
            frame_clock_set_manual(0);
            actor_control->state = (uint16)0;
            break;
        default:
            break;
        }
    }
    particles_tick(1);
    ground_effects_tick(1);
    if (intro_showcase.camera_complete) {
        intro_showcase_update_camera(&actor_identity[0], &actor_identity[1], 2);
    } else if (!(intro_showcase.control_flags & 1)) {
        val = camera_update_sequence(0, 0, 0);
        intro_showcase.camera_complete = (val);
    }
    if (intro_showcase.fade_enabled) {
        if ((sint32)intro_showcase.fade_level >= 257)
            intro_showcase.fade_level = (256);
        packet = work_memory.packet_cursor;
        ordering = graphics_ui_ordering_entry(0);
        level = intro_showcase.fade_level;
        packet = scr_append_fade(ordering + 1, packet, level + 256);
        paused = intro_showcase.control_flags & 1;
        work_memory.packet_cursor = packet;
        if (!paused) {
            level = intro_showcase.fade_level;
            val = intro_showcase.fade_step;
            intro_showcase.fade_level = (level + val);
        }
    }
    intro_showcase.control_flags = (0);
    timer = intro_showcase.tick;
    val = actor_motion.playback[0].frame;
    second_val = actor_motion.playback[1].frame;
    intro_showcase.tick = (timer + 1);
    actor_motion.playback[0].prev_frame = (uint16)val;
    actor_motion.playback[1].prev_frame = (uint16)second_val;
    return result;
}

static const STAGE_FLOOR_TILE intro_floor_tiles[10][10] = {
    {
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
    },
    {
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
    },
    {
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
    },
    {
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
    },
    {
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
    },
    {
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
    },
    {
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
    },
    {
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
    },
    {
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
        {0x00088000, 0x7B450000}, {0x0008C000, 0x7B460000},
    },
    {
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
        {0x00180000, 0x7B470000}, {0x00184000, 0x7B480000},
    },
};

static uint32 intro_floor_draw_tiles(uint32 x, uint32 z)
{
    WORK_ORDERING_TABLE *ordering_header;
    uint32 shifted_x, shifted_z, quotient_x, quotient_z, high;
    uint32 tile_x, tile_z, first, second, idx;
    const WORK_ORDERING_TABLE *ordering;
    const uint8 *carry;
    STAGE_GRID_SCRATCH *scratch;
    STAGE_UV_QUAD *uv_table;
    const STAGE_UV_QUAD *rotation;
    uint32 *scr;
    uint16 *depths;
    const uint32 *grid;
    uint32 pitch, height, threshold, row, column, map_x, split_count, split_packets;
    uint32 corners, p0, p1, p2, p3, tex, pal, key, link;
    uint32 quarter, u, v, page, tmp;
    uint32 top_x, top_y, left_x, left_y, bottom_x, bottom_y, right_x, right_y;
    uint32 center_x, center_y;
    POLY_FT4 *poly, *small_poly;
    uint32 *ot_entry;
    uint32 uv0, uv1, uv2, uv3;
    sint32 s, scr_y, x0, x1, x2, x3, y0, y1, y2, y3;
    FUNCTION_MARKER(0x800D4ADC, "SLUS_004.02-BNS-logical-07");
    shifted_x = x + 900;
    shifted_z = z + 900;
    high = (((sint64)(sint32)shifted_x * (sint32)0x91A2B3C5) >> 32);
    quotient_x = (uint32)((sint32)(high + shifted_x) >> 10) - (uint32)((sint32)shifted_x >> 31);
    if ((sint32)shifted_x < 0)
        --quotient_x;
    high = (((sint64)(sint32)shifted_z * (sint32)0x91A2B3C5) >> 32);
    quotient_z = (uint32)((sint32)(high + shifted_z) >> 10) - (uint32)((sint32)shifted_z >> 31);
    if ((sint32)shifted_z < 0)
        --quotient_z;
    tile_x = ((sint32)quotient_x % 10);
    if ((sint32)tile_x < 0)
        tile_x += 10;
    tile_z = ((sint32)quotient_z % 10);
    if ((sint32)tile_z < 0)
        tile_z += 10;
    tile_z = 9 - tile_z;
    scratch = &render_workspace.grid;
    uv_table = scratch->normal.uv;
    for (idx = 0; idx < 4; ++idx) {
        first = stage_scene.intro_grid.uv[idx].words[0];
        second = stage_scene.intro_grid.uv[idx].words[1];
        uv_table[idx].words[0] = first;
        uv_table[idx].words[1] = second;
    }
    camera_apply_gte_origin(quotient_x * 1800, 0, quotient_z * 1800);
    carry = work_memory.grid_carry;
    scr = scratch->scr;
    depths = scratch->normal.depths;
    stage_scene_project_vertices(carry, scr, depths);
    ordering_header = work_memory.ordering_table;
    ordering = ordering_header;
    split_packets = 0;
    split_count = 0;
    grid = stage_scene.grid.quads;
    poly = stage_scene.floor_packets.intro[frame_clock.draw_bank];
    pitch = (camera_state.transform.data.pitch);
    s = rsin(((pitch + 239) & 0xFFF));
    if (s) {
        height = (camera_state.transform.data.pos.y);
        if ((sint32)height < 0)
            height = 0 - height;
        threshold = camera_divide(height << 12, s);
    } else {
        threshold = 0;
    }
    threshold += INTRO_FLOOR_SPLIT_DISTANCE;
    for (row = 0; row < 10; ++row) {
        map_x = tile_x;
        for (column = 0; column < 10; ++column) {
            corners = grid[((uint32)(sint32)(sint16)(column * 4 + row * 40)) / 4];
            p0 = corners & 255;
            p1 = (corners >> 8) & 255;
            p2 = (corners >> 16) & 255;
            p3 = corners >> 24;
            if (!depths[p0] || !depths[p1] ||
                !depths[p2] || !depths[p3])
                goto next_tile;
            scr_y = (sint16)(scr[p0] >> 16);
            if (scr_y < 0 || scr_y >= 480) {
                scr_y = (sint16)(scr[p1] >> 16);
                if (scr_y < 0 || scr_y >= 480) {
                    scr_y = (sint16)(scr[p2] >> 16);
                    if (scr_y < 0 || scr_y >= 480) {
                        scr_y = (sint16)(scr[p3] >> 16);
                        if (scr_y < 0 || scr_y >= 480)
                            goto next_tile;
                    }
                }
            }
            if ((uint16)scr[p0] >= 368 && (uint16)scr[p1] >= 368 &&
                (uint16)scr[p2] >= 368 && (uint16)scr[p3] >= 368)
                goto next_tile;
            first = scr[p0];
            poly->p[0].xy.xy = first;
            poly->p[1].xy.xy = scr[p1];
            poly->p[2].xy.xy = scr[p2];
            poly->p[3].xy.xy = scr[p3];
            tex = intro_floor_tiles[tile_z][map_x].attributes;
            pal = intro_floor_tiles[tile_z][map_x].pal;
            rotation = &uv_table[tex >> 30];
            tex &= 0x3FFFFFFF;
            key = stage_scene.intro_grid.cell_layer[tile_z][map_x];
            if ((sint32)split_count >= STAGE_INTRO_SPLIT_LIMIT ||
                ((sint32)depths[p0] >= (sint32)threshold &&
                 (sint32)depths[p1] >= (sint32)threshold &&
                 (sint32)depths[p2] >= (sint32)threshold &&
                 (sint32)depths[p3] >= (sint32)threshold &&
                 (uint32)camera_state.transform.data.pitch - 1024 >= 513)) {
                uv0 = rotation->vertex[0].uv;
                uv1 = rotation->vertex[1].uv;
                uv2 = rotation->vertex[2].uv;
                uv3 = rotation->vertex[3].uv;
                u = tex & 0xFFFF;
                poly->p[0].uv_attr = pal | (u + uv0);
                poly->p[1].uv_attr = (tex & 0x39FF0000) | (u + uv1);
                poly->p[2].uv_attr = u + uv2;
                poly->p[3].uv_attr = u + uv3;
                link = 1021 - key;
                ot_entry = graphics_game_ordering_entry(ordering, link);
                setlen(poly, 9);
                AddPrim(ot_entry, poly);
            } else {
                small_poly = &stage_scene.floor_packets.intro_split[frame_clock.draw_bank][split_packets];
                u = tex;
                v = (tex >> 8) & 255;
                page = (tex >> 16) & 0x39FF;
                ++split_count;
                link = 1021 - key;
                ot_entry = graphics_game_ordering_entry(ordering, link);
                x0 = poly->p[0].xy.x;
                x1 = poly->p[1].xy.x;
                y0 = poly->p[0].xy.y;
                y1 = poly->p[1].xy.y;
                top_x = ((x0 + x1) / 2);
                top_y = ((y0 + y1) / 2);
                x2 = poly->p[2].xy.x;
                y2 = poly->p[2].xy.y;
                left_x = ((x0 + x2) / 2);
                left_y = ((y0 + y2) / 2);
                x3 = poly->p[3].xy.x;
                y3 = poly->p[3].xy.y;
                bottom_x = ((x2 + x3) / 2);
                bottom_y = ((y2 + y3) / 2);
                right_x = ((x1 + x3) / 2);
                right_y = ((y1 + y3) / 2);
                center_x = (((sint16)left_x + (sint16)right_x) / 2);
                center_y = (((sint16)top_y + (sint16)bottom_y) / 2);
                for (quarter = 0; quarter < 4; ++quarter) {
                    switch (quarter) {
                    case 0:
                        tmp = (uint16)poly->p[0].xy.x;
                        small_poly->p[0].xy.x = (sint16)tmp;
                        tmp = (uint16)poly->p[0].xy.y;
                        small_poly->p[1].xy.x = (sint16)top_x;
                        small_poly->p[1].xy.y = (sint16)top_y;
                        small_poly->p[2].xy.y = (sint16)left_y;
                        small_poly->p[3].xy.x = (sint16)center_x;
                        small_poly->p[3].xy.y = (sint16)center_y;
                        small_poly->p[0].uv.u = (uint8)u;
                        small_poly->p[0].uv.v = (uint8)v;
                        small_poly->p[1].uv.u = (uint8)(u + 31);
                        small_poly->p[1].uv.v = (uint8)v;
                        small_poly->p[2].uv.u = (uint8)u;
                        small_poly->p[2].uv.v = (uint8)(v + 31);
                        small_poly->p[3].uv.u = (uint8)(u + 31);
                        small_poly->p[3].uv.v = (uint8)(v + 31);
                        small_poly->p[0].xy.y = (sint16)tmp;
                        small_poly->p[2].xy.x = (sint16)left_x;
                        break;
                    case 1:
                        small_poly->p[0].xy.x = (sint16)top_x;
                        small_poly->p[0].xy.y = (sint16)top_y;
                        tmp = (uint16)poly->p[1].xy.x;
                        small_poly->p[1].xy.x = (sint16)tmp;
                        tmp = (uint16)poly->p[1].xy.y;
                        small_poly->p[2].xy.x = (sint16)center_x;
                        small_poly->p[2].xy.y = (sint16)center_y;
                        small_poly->p[3].xy.x = (sint16)right_x;
                        small_poly->p[3].xy.y = (sint16)right_y;
                        small_poly->p[0].uv.u = (uint8)(u + 32);
                        small_poly->p[0].uv.v = (uint8)v;
                        small_poly->p[1].uv.u = (uint8)(u + 63);
                        small_poly->p[1].uv.v = (uint8)v;
                        small_poly->p[2].uv.u = (uint8)(u + 32);
                        small_poly->p[2].uv.v = (uint8)(v + 31);
                        small_poly->p[3].uv.u = (uint8)(u + 63);
                        small_poly->p[3].uv.v = (uint8)(v + 31);
                        small_poly->p[1].xy.y = (sint16)tmp;
                        break;
                    case 2:
                        small_poly->p[0].xy.y = (sint16)left_y;
                        small_poly->p[1].xy.x = (sint16)center_x;
                        small_poly->p[1].xy.y = (sint16)center_y;
                        small_poly->p[0].xy.x = (sint16)left_x;
                        tmp = (uint16)poly->p[2].xy.x;
                        small_poly->p[2].xy.x = (sint16)tmp;
                        tmp = (uint16)poly->p[2].xy.y;
                        small_poly->p[3].xy.y = (sint16)bottom_y;
                        small_poly->p[0].uv.u = (uint8)u;
                        small_poly->p[0].uv.v = (uint8)(v + 32);
                        small_poly->p[1].uv.u = (uint8)(u + 31);
                        small_poly->p[1].uv.v = (uint8)(v + 32);
                        small_poly->p[2].uv.u = (uint8)u;
                        small_poly->p[2].uv.v = (uint8)(v + 63);
                        small_poly->p[3].uv.u = (uint8)(u + 31);
                        small_poly->p[3].uv.v = (uint8)(v + 63);
                        small_poly->p[3].xy.x = (sint16)bottom_x;
                        small_poly->p[2].xy.y = (sint16)tmp;
                        break;
                    case 3:
                        small_poly->p[0].xy.x = (sint16)center_x;
                        small_poly->p[0].xy.y = (sint16)center_y;
                        small_poly->p[1].xy.x = (sint16)right_x;
                        small_poly->p[1].xy.y = (sint16)right_y;
                        small_poly->p[2].xy.y = (sint16)bottom_y;
                        small_poly->p[2].xy.x = (sint16)bottom_x;
                        tmp = (uint16)poly->p[3].xy.x;
                        small_poly->p[3].xy.x = (sint16)tmp;
                        tmp = (uint16)poly->p[3].xy.y;
                        small_poly->p[0].uv.u = (uint8)(u + 32);
                        small_poly->p[0].uv.v = (uint8)(v + 32);
                        small_poly->p[1].uv.u = (uint8)(u + 63);
                        small_poly->p[1].uv.v = (uint8)(v + 32);
                        small_poly->p[2].uv.u = (uint8)(u + 32);
                        small_poly->p[2].uv.v = (uint8)(v + 63);
                        small_poly->p[3].uv.u = (uint8)(u + 63);
                        small_poly->p[3].uv.v = (uint8)(v + 63);
                        small_poly->p[3].xy.y = (sint16)tmp;
                        break;
                    }
                    small_poly->p[1].attr = (uint16)page;
                    small_poly->p[0].attr = (uint16)(pal >> 16);
                    setlen(small_poly, 9);
                    AddPrim(ot_entry, small_poly);
                    ++small_poly;
                }
                split_packets += 4;
            }
next_tile:
            ++poly;
            if (++map_x >= 10)
                map_x = 0;
        }
        if ((sint32)--tile_z < 0)
            tile_z = 9;
    }
    return 0;
}

uint32 intro_floor_draw(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 point[3];
    uint32 pitch, idx, first, second, angle, c, s;
    sint32 facing;
    FUNCTION_MARKER(0x800D494C, "SLUS_004.02-BNS-logical-07");
    pitch = (camera_state.transform.data.pitch);
    idx = ((pitch + 239) & 0xFFF) * 2;
    facing = rsin(idx >> 1);
    stage_scene.floor_visible = facing > 0;
    if (facing <= 0)
        return 0;
    if ((pitch & 0xFFF) && !(pitch & 0x800) && camera_state.transform.data.pos.y < -1720) {
        intro_floor_camera_focus(point);
    } else {
        first = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
        second = actor_pose_root[(uint32)(opponent - actor_identity)].word[5];
        point[0] = camera_divide(first + second, 2);
        first = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
        second = actor_pose_root[(uint32)(opponent - actor_identity)].word[7];
        pitch = (camera_state.transform.data.pitch);
        point[2] = camera_divide(first + second, 2);
        angle = pitch & 0xFFF;
        if (pitch & 0x800)
            angle -= 4096;
        if ((sint32)angle < -37) {
            idx = (((uint32)camera_state.transform.data.yaw + 1024) & 0xFFF) * 2;
            c = rcos((idx) >> 1);
            s = rsin((idx) >> 1);
            point[0] -= camera_divide(c * 1800, 4096);
            point[2] -= camera_divide(s * 1800, 4096);
        }
    }
    return intro_floor_draw_tiles(point[0], point[2]);
}

uint32 intro_floor_prepare(void)
{
    uint32 keys[40];
    uint32 count = 0;
    uint32 row, column, key, idx;
    FUNCTION_MARKER(0x800D4440, "SLUS_004.02-BNS-logical-07");
    intro_floor_init_grid();
    for (row = 0; row < 10; ++row) {
        for (column = 0; column < 10; ++column) {
            key = intro_floor_tiles[row][column].attributes & 0x39FFFFFF;
            for (idx = 0; idx < count; ++idx) {
                if (keys[idx] == key)
                    break;
            }
            if (idx < count) {
                stage_scene.intro_grid.cell_layer[row][column] = (uint8)idx;
            } else {
                stage_scene.intro_grid.cell_layer[row][column] = (uint8)count;
                keys[count] = key;
                ++count;
            }
        }
    }
    return (sint16)count < 41 ? 0 : 0xFFFFFFFF;
}

static void intro_floor_init_grid(void)
{
    static const uint16 coords[16] = {
        0, 63, 0x3F00, 0x3F3F, 0x3F00, 0, 0x3F3F, 63,
        0x3F3F, 0x3F00, 63, 0, 63, 0x3F3F, 0, 0x3F00
    };
    uint32 grp, buffer, idx;
    FUNCTION_MARKER(0x800D4220, "SLUS_004.02-BNS-logical-07");
    DrawSync(0);
    stage_scene_load_grid(0);
    for (grp = 0; grp < 2; ++grp) {
        for (buffer = 0; buffer < 2; ++buffer) {
            POLY_FT4 *packets = grp ? stage_scene.floor_packets.intro_split[buffer] :
                stage_scene.floor_packets.intro[buffer];
            uint32 count = grp ? STAGE_INTRO_SPLIT_PACKETS : STAGE_GRID_QUAD_WORDS;
            for (idx = 0; idx < count; ++idx) {
                POLY_FT4 *polygon = &packets[idx];
                SetPolyFT4(polygon);
                setRGB0(polygon, 103, 103, 103);
                SetSemiTrans(polygon, 0);
                SetShadeTex(polygon, 0);
            }
        }
    }
    for (idx = 0; idx < 16; ++idx)
        stage_scene.intro_grid.uv[idx / 4].vertex[idx % 4].uv = coords[idx];
}

static uint32 intro_configure_match(uint32 mode, uint32 option)
{
    MATCH_SESSION *state = &match_control.session;
    uint32 idx, first, second, third, sel, val;
    FUNCTION_MARKER(0x800D2A0C, "SLUS_004.02-BNS-logical-07");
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
    for (idx = 0x24; idx <= 0x34; idx += 4)
        state->progress.word[(idx - 0x24) / 4] = (0);
    match_control.join_locked = (uint16)0;
    first = game_settings.continue_character_change;
    second = game_settings.quick_select;
    third = game_settings.fight_count;
    match_control.demo_active = (uint16)0;
    state->options.data.selection.data.change_character = (uint8)first;
    state->options.data.selection.data.quick_select = (uint8)second;
    state->round_limit = (uint8)third;
    match_control.difficulty = (game_settings.difficulty);
    match_control.round_time_setting = (game_settings.round_time);
    match_control.guard_damage = (game_settings.guard_damage);
    match_control.ai_level = (uint8)0;
    for (idx = 0; idx < 2; ++idx) {
        pad_set_rumble_enabled(idx, game_settings.rumble[idx]);
        match_update_selection_modifier(idx);
        actor_health_clear(idx);
        if (!game_settings.cursor_hold)
            game_settings.cursor[idx] = (uint8)88;
        match_control.sel_character[(idx * 2) >> 1] = (uint16)22;
        match_control.sel_costume[(idx * 2) >> 1] = (uint16)0;
        match_control.selection_retained[(idx * 2) >> 1] = (uint16)0;
        match_control.human_enabled[(idx * 2) >> 1] = (uint16)0;
    }
    sel = (option ^ 1) & 1;
    match_select_primary(sel);
    match_control.human_enabled[(sel * 2) >> 1] = (uint16)1;
    replay_reset_control(0);
    switch (mode) {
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
        goto team_state;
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
        for (idx = 4; idx <= 10; ++idx)
            state->options.byte[idx - 4] = (uint8)0;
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
        for (idx = 5; idx <= 10; ++idx)
            state->options.byte[idx - 4] = (uint8)0;
        state->options.data.selection.data.skip = (uint8)0;
        state->round_limit = (uint8)0;
        match_control.round_time_setting = (uint16)5;
        match_control.damage_disabled = (1);
        match_control.guard_damage = (uint16)0;
        goto finish;
    case 6:
        for (idx = 4; idx <= 9; ++idx)
            state->options.byte[idx - 4] = (uint8)0;
        state->options.data.early_result_policy = (uint8)1;
        state->options.data.defeat_policy = (uint8)1;
        state->options.data.selection.data.skip = (uint8)0;
        pad_set_rumble_enabled(0, 0);
        pad_set_rumble_enabled(1, 0);
        match_control.round_time_setting = (uint16)2;
        match_control.demo_active = (uint16)1;
        intro_select_demo_fighters();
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
team_state:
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
        for (idx = 5; idx <= 12; ++idx)
            state->options.byte[idx - 4] = (uint8)0;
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
    val = intro_match_selection_variant(mode);
    state->selection_variant = (uint8)val;
    game_flow.scr = (uint16)7;
    game_flow.phase = (uint16)0;
    return 0x800B0000;
}

static uint32 intro_presentation_packets[2][3840 / sizeof(uint32)];

static void intro_presentation_draw(uint32 flags)
{
    uint32 *ordering;
    uint32 packet, clut, idx, column, row, width, height;
    FUNCTION_MARKER(0x800D2614, "SLUS_004.02-BNS-logical-07");
    switch (flags) {
    case 0:
        ordering = graphics_ui_ordering_entry(0);
        packet = work_memory.packet_cursor;
        packet = graphics_append_native_three_word_packet(ordering, packet, 0x60000000, 0, 0x01E00170);
        work_memory.packet_cursor = packet;
        return;
    case 1:
    case 7:
        return;
    case 2:
        pad_draw_start_prompt();
        goto logo;
    case 3:
logo:
        packet = work_memory.packet_cursor;
        ordering = graphics_ui_ordering_entry(0);
        packet = spr_draw_tex_rect(ordering + 7, packet, 151, 388, 72, 16, 800, 0, 0x7820, 0);
        work_memory.packet_cursor = packet;
        goto captions;
    case 4:
captions:
        frontend_draw_copyright();
        goto first_palette;
    case 5:
first_palette:
        clut = 0x7EA0;
        break;
    case 6:
        clut = 0x7D20;
        break;
    default:
        ordering = graphics_ui_ordering_entry(0);
        packet = work_memory.packet_cursor;
        packet = scr_append_fade(ordering + 7, packet, 0);
        work_memory.packet_cursor = packet;
        return;
    }
    for (idx = 0; idx < 6; ++idx) {
        column = idx % 3;
        row = idx / 3;
        width = column == 2 ? 112 : 128;
        height = row ? 224 : 256;
        ordering = graphics_ui_ordering_entry(0);
        if (!idx)
            packet = work_memory.packet_cursor;
        else
            work_memory.packet_cursor = packet;
        packet = spr_draw_tex_rect(ordering, packet, column * 128, row * 256,
            width, height, 512 + column * 64, row * 256, clut + idx * 64, 128);
    }
    work_memory.packet_cursor = packet;
}

static uint32 intro_presentation_clear_borders(void)
{
    sint16 rect[4];
    uint32 top, width, bottom, remaining;
    FUNCTION_MARKER(0x800D31A0, "SLUS_004.02-BNS-logical-07");
    top = render_viewport.y;
    width = render_viewport.w;
    if (top) {
        rect[0] = 0;
        rect[1] = 0;
        rect[2] = width;
        rect[3] = top;
        image_transfer_enqueue_clear(rect);
        top = render_viewport.y;
    }
    bottom = top + (uint32)render_viewport.h;
    remaining = 480 - bottom;
    if (!remaining)
        return remaining;
    rect[0] = 0;
    rect[1] = bottom;
    rect[2] = width;
    rect[3] = remaining;
    return image_transfer_enqueue_clear(rect);
}

void intro_presentation_update(void)
{
    uint32 *ordering;
    uint32 phase, first, second, timer, packet, level, flags, idx, saved;
    UI_PACKET_BANK bank;
    const UI_PACKET_BANK *saved_bank;
    FUNCTION_MARKER(0x800D3228, "SLUS_004.02-BNS-logical-07");
    if ((sint16)game_flow.phase > 0 && pad_any_start_pressed()) {
        game_flow_advance_cycle();
        sound_stop_music_and_voices(1);
        sound_play_transition_effect();
        pad_reset_rumble_events();
        game_flow_start_frontend(4);
        return;
    }
    phase = (sint16)game_flow.phase;
    switch (phase) {
    case 0:
        work_memory_configure(4);
        first = game_settings.scr_x;
        second = game_settings.scr_y;
        gs_set_display_screen(&(PSX_RECT){(sint8)first, (sint8)second, 258, 240});
        frame_clock_update_timer_target();
        intro_presentation_clear_borders();
        match_control.session.mode = (6);
        match_control.session.selection_status = (uint8)0;
        match_control.demo_active = (uint16)1;
        pad_set_rumble_enabled(0, 0);
        pad_set_rumble_enabled(1, 0);
        resource_cache_invalidate(31);
        camera_state.finish_transform_active = 0;
        game_flow.phase = (uint16)1;
        intro_showcase.draw_flags = 8;
        game_flow.timer = (0);
        break;
    case 1:
        intro_showcase.draw_flags = 0;
        intro_showcase_begin();
        game_flow.phase = (uint16)2;
        break;
    case 2:
        intro_showcase.draw_flags = 7;
        if (intro_showcase_update())
            game_flow.phase = (uint16)3;
        break;
    case 3:
        intro_showcase.draw_flags = 7;
        {
            tim_load_archive(intro_transition_texs.data, intro_transition_texs.bytes, NULL);
        }
        game_flow.phase = (uint16)4;
        break;
    case 4:
        intro_showcase.draw_flags = 5;
        game_flow.timer = (256);
        game_flow.phase = (uint16)5;
        goto fade_in;
    case 5:
fade_in:
        timer = game_flow.timer;
        if ((sint32)timer > 0) {
            level = timer + 253;
            packet = work_memory.packet_cursor;
            ordering = graphics_ui_ordering_entry(0);
            game_flow.timer = (timer - 3);
            work_memory.packet_cursor = scr_append_fade(ordering + 3, packet, level);
        } else {
            game_flow.timer = (300);
            game_flow.phase = (uint16)6;
        }
        break;
    case 6:
        timer = game_flow.timer;
        intro_showcase.draw_flags = 2;
        --timer;
        game_flow.timer = (timer);
        if (!timer) {
            game_flow.timer = (256);
            game_flow.phase = (uint16)7;
        }
        break;
    case 7:
        timer = game_flow.timer;
        if ((sint32)timer > 0) {
            packet = work_memory.packet_cursor;
            ordering = graphics_ui_ordering_entry(0);
            level = timer - 8;
            game_flow.timer = (level);
            work_memory.packet_cursor = scr_append_fade(ordering + 7, packet, level);
        } else {
            intro_showcase.draw_flags = 8;
            game_flow.phase = (uint16)8;
        }
        break;
    default:
        game_flow.timer = (256);
        game_flow_advance_cycle();
        intro_showcase.draw_flags = 8;
        intro_configure_match(6, 0);
        break;
    }
    flags = intro_showcase.draw_flags;
    idx = frame_clock.draw_bank;
    if (!gpu_register_packet_range(intro_presentation_packets, sizeof(intro_presentation_packets)))
        abort();
    bank.words = intro_presentation_packets[idx];
    bank.size = sizeof(intro_presentation_packets[0]);
    saved = work_memory.packet_cursor;
    saved_bank = work_memory.ui_packet_bank;
    work_memory.packet_cursor = 0;
    work_memory.ui_packet_bank = &bank;
    intro_presentation_draw(flags);
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = saved;
}

static uint32 intro_relocate_motion_banks(void)
{
    FUNCTION_MARKER(0x800D41C8, "SLUS_004.02-BNS-logical-07");
    actor_motion_invalidate(-1);
    actor_motion_relocate_intro(work_memory.animation_banks);
    actor_motion_relocate_bank(0);
    return actor_motion_relocate_bank(1);
}

static uint32 intro_showcase_begin(void)
{
    FUNCTION_MARKER(0x800D36B0, "SLUS_004.02-BNS-logical-07");
    intro_showcase.phase = (0);
    match_control.demo_active = (uint16)1;
    round_state.simulation_hold = (0);
    round_state.pause.owner = (0);
    round_state.pause.sim_owner = (0);
    round_state.pause.prev_owner = (0);
    intro_showcase.control_flags = (0);
    intro_showcase.fade_enabled = (0);
    actor_identity[0].motion_character = (uint16)0xFFFE;
    actor_identity[1].motion_character = (uint16)0xFFFE;
    intro_relocate_motion_banks();
    actor_routing[0].back_color_override = (uint8)0;
    actor_routing[1].back_color_override = (uint8)0;
    actor_routing[2].back_color_override = (uint8)0;
    match_control.session.selection_detail = (uint8)1;
    return 0x800B0000;
}

void intro_showcase_get_auxiliary(uint32 idx, ACTOR_AUX_RESOURCE_SOURCE *src)
{
    uint32 offset;
    uint32 val;
    FUNCTION_MARKER(0x800D35C4, "SLUS_004.02-BNS-logical-07");
    offset = intro_auxiliary_members[(uint32)(sint8)intro_showcase.selection];
    val = resource_archive_member_address(work_resource_storage_input(), (RESOURCE_ARCHIVE_SECTION){.address = 0x8010BE40}, (offset + idx));
    src->encoded_base = val;
    {
        uint32 bytes = sizeof(ACTOR_AUX_RESOURCE_WIRE);
        uint32 archive_size = resource_file_size((uint32)(sint8)intro_showcase.selection + 69);
        uint32 member = offset + idx;
        uint32 member_offset = val - 0x8010BE40;

        if (archive_size >= 12 && archive_size <= 0x80200000u - 0x8010BE40u &&
            member <= (archive_size - 12) / 8) {
            ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
            uint8 *resource_bytes = storage.data;
            const uint8 *archive = resource_bytes + (0x8010BE40u - 0x800B0548u);
            uint32 len;

            memcpy(&len, archive + member * 8 + 8, sizeof(len));
            if (member_offset <= archive_size && len <= archive_size - member_offset &&
                len >= bytes)
                bytes = len;
        }
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        XASSERT(storage.data != NULL && val >= storage.address &&
            val - storage.address <= storage.size);
        src->resource = auxiliary_resource_rec((ACTOR_RESOURCE_INPUT){
            storage.data + (val - storage.address), val,
            storage.size - (val - storage.address)}, bytes);
    }
}

void intro_showcase_load_resources(void)
{
    uint32 selection;
    FUNCTION_MARKER(0x800D3604, "SLUS_004.02-BNS-logical-07");
    frame_clock_adjust_draw_hold(1);
    tim_upload_sequence(intro_showcase_texs.data, intro_showcase_texs.bytes);
    frame_clock_adjust_draw_hold(0);
    selection = game_settings.intro_selection;
    intro_showcase.selection = (uint8)selection;
    selection = (sint32)(sint8)selection;
    intro_showcase.model_map = intro_model_maps + selection * 45;
    resource_load_begin(RESOURCE_LOAD_INTRO_ARCHIVE, (selection + 69));
}

void intro_showcase_start_music(void)
{
    FUNCTION_MARKER(0x800D368C, "SLUS_004.02-BNS-logical-07");
    music_play(0, 1);
}

static uint32 intro_showcase_get_resources(const ACTOR_IDENTITY *actor, RESOURCE_ARCHIVE_SECTION *tex_output, ACTOR_MODEL_RESOURCE_SOURCE *second_output, ACTOR_AUX_RESOURCE_SOURCE *third_output)
{
    uint32 character;
    uint32 side;
    const sint8 *table;
    uint32 resource;
    uint32 val;
    RESOURCE_ARCHIVE_SECTION directory = {.address = 0x8010BE40};

    FUNCTION_MARKER(0x80035B28, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    character = (sint16)identity_actor->model;
    side = (uint32)(actor - actor_identity);
    // Logical 07 resource getters D3554, D3598 and D3570
    table = intro_showcase.model_map;
    resource = table[character];
    val = resource_archive_member_address(work_resource_storage_input(), directory, ((resource << 1) | 1));
    tex_output->address = val;
    tex_output->data = NULL;
    tex_output->size = 0;
    {
        uint32 archive_size = resource_file_size((uint32)(sint8)intro_showcase.selection + 69);
        uint32 member = (resource << 1) | 1;
        uint32 offset = val - 0x8010BE40;
        if (archive_size >= 12 && member <= (archive_size - 12) / 8) {
            ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
            uint8 *resource_bytes = storage.data;
            const uint8 *archive_bytes;
            if (archive_size > 0x80200000u - 0x8010BE40u)
                abort();
            archive_bytes = resource_bytes + (0x8010BE40u - 0x800B0548u);
            uint32 len;
            memcpy(&len, archive_bytes + member * 8 + 8, sizeof(len));
            if (offset <= archive_size && len <= archive_size - offset) {
                tex_output->data = archive_bytes + offset;
                tex_output->size = len;
                directory.data = archive_bytes;
                directory.size = archive_size;
            }
        }
    }
    val = resource_archive_member_address(work_resource_storage_input(), directory, (resource << 1));
    second_output->encoded_base = val;
    {
        uint32 model_size = ACTOR_MODEL_RECORD_COUNT * sizeof(ACTOR_MODEL_RECORD_WIRE);
        uint32 member = resource << 1;
        uint32 offset = val - directory.address;

        if (directory.data && directory.size >= 12 && member <= (directory.size - 12) / 8) {
            uint32 len;

            memcpy(&len, directory.data + member * 8 + 8, sizeof(len));
            if (offset <= directory.size && len <= directory.size - offset &&
                len >= model_size)
                model_size = len;
        }
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        XASSERT(storage.data != NULL && val >= storage.address &&
            val - storage.address <= storage.size);
        second_output->recs = model_resource_recs((ACTOR_RESOURCE_INPUT){
            storage.data + (val - storage.address), val,
            storage.size - (val - storage.address)}, model_size);
    }
    work_memory.sel_models[side] = *second_output;
    // Logical 07 D35C4 consumes the cached actor side in A0
    intro_showcase_get_auxiliary(side, third_output);
    return third_output->encoded_base;
}

const uint32 *intro_showcase_animation_recs(void)
{
    static const uint32 recs[23] = {
        0x800DD928, 0x800DD960, 0x800DD998, 0x800DD9D0,
        0x800DDA08, 0x800DDA40, 0x800DDA78, 0x800DDAB0,
        0x800DDAE8, 0x800DDB20, 0x800DDB58, 0x800DDB90,
        0x800DDBC8, 0x800DDC00, 0x800DDC38, 0x800DDC70,
        0x800DDCA8, 0x800DDCE0, 0x800DDD18, 0x800DDD50,
        0x800DDD88, 0x800DDDC0, 0x800DDDF8
    };
    return recs;
}

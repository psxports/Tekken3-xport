#include <string.h>

#include "replay.h"
#include "game_functions.h"
#include "hd.h"

static uint32 replay_clear_event(void);
static uint32 replay_dispatch_event(void);

static const uint8 replay_banner[15] = {'%', 'c', '%', 'f', '%', 'H', '%', 'V', 'R', 'E', 'P', 'L', 'A', 'Y', 0};

typedef struct REPLAY_ACTOR_SAMPLE
{
    uint32 pose_pos[3];
    uint32 pos[3];
    uint16 angles[3];
    uint8 tex_frame[2];
    uint8 src_frame;
    uint8 target_frame;
    uint8 frame;
    uint8 blend_duration;
    uint8 flags;
    uint8 auxiliary;
    uint8 amplitude_half;
    uint8 blend_flags;
} REPLAY_ACTOR_SAMPLE;

typedef struct REPLAY_ACTOR_WIRE_RECORD
{
    uint32 animation;
    uint32 src_animation;
    uint32 target_animation;
    REPLAY_ACTOR_SAMPLE sample;
} REPLAY_ACTOR_WIRE_RECORD;

typedef char REPLAY_ACTOR_WIRE_RECORD_LAYOUT[sizeof(REPLAY_ACTOR_SAMPLE) == 40 && sizeof(REPLAY_ACTOR_WIRE_RECORD) == 52 && offsetof(REPLAY_ACTOR_WIRE_RECORD, sample) == 12 && offsetof(REPLAY_ACTOR_SAMPLE, pose_pos) == 0 && offsetof(REPLAY_ACTOR_SAMPLE, pos) == 12 && offsetof(REPLAY_ACTOR_SAMPLE, angles) == 24 && offsetof(REPLAY_ACTOR_SAMPLE, tex_frame) == 30 && offsetof(REPLAY_ACTOR_SAMPLE, src_frame) == 32 && offsetof(REPLAY_ACTOR_SAMPLE, flags) == 36 && offsetof(REPLAY_ACTOR_SAMPLE, blend_flags) == 39 ? 1 : -1];

typedef struct REPLAY_ACTOR_RECORD
{
    uint32 animation_identity;
    uint32 src_animation_identity;
    uint32 target_animation_identity;
    REPLAY_ACTOR_SAMPLE sample;
} REPLAY_ACTOR_RECORD;

typedef struct REPLAY_BALL_RECORD
{
    uint32 pos[3];
    uint32 pos_tail;
    uint32 rotation_xy;
    uint8 reserved[4];
    uint8 appearance;
    uint8 phase_val;
    uint16 deform_x;
    uint16 deform_y;
    uint16 deform_z;
    uint16 deform_tail;
    uint16 deform_amount;
} REPLAY_BALL_RECORD;

typedef char REPLAY_BALL_RECORD_LAYOUT[sizeof(REPLAY_BALL_RECORD) == 36 && offsetof(REPLAY_BALL_RECORD, pos_tail) == 12 && offsetof(REPLAY_BALL_RECORD, rotation_xy) == 16 && offsetof(REPLAY_BALL_RECORD, reserved) == 20 && offsetof(REPLAY_BALL_RECORD, appearance) == 24 && offsetof(REPLAY_BALL_RECORD, phase_val) == 25 && offsetof(REPLAY_BALL_RECORD, deform_x) == 26 && offsetof(REPLAY_BALL_RECORD, deform_y) == 28 && offsetof(REPLAY_BALL_RECORD, deform_z) == 30 && offsetof(REPLAY_BALL_RECORD, deform_tail) == 32 && offsetof(REPLAY_BALL_RECORD, deform_amount) == 34 ? 1 : -1];

enum
{
    REPLAY_ACTOR_FRAME_COUNT = 300,
    REPLAY_BALL_RING_COUNT = 30
};

typedef struct REPLAY_EVENT
{
    uint16 val;
    uint8 kind;
    uint8 actor;
} REPLAY_EVENT;

typedef struct REPLAY_ARENA
{
    REPLAY_ACTOR_RECORD actor_frames[2][REPLAY_ACTOR_FRAME_COUNT];
    REPLAY_ACTOR_RECORD snapshots[2];
    REPLAY_EVENT events[REPLAY_ACTOR_FRAME_COUNT];
    REPLAY_BALL_RECORD ball_frames[REPLAY_BALL_RING_COUNT];
} REPLAY_ARENA;

typedef char REPLAY_ARENA_LAYOUT[sizeof(REPLAY_ACTOR_RECORD) == sizeof(REPLAY_ACTOR_WIRE_RECORD) && offsetof(REPLAY_ACTOR_RECORD, animation_identity) == 0 && offsetof(REPLAY_ACTOR_RECORD, src_animation_identity) == 4 && offsetof(REPLAY_ACTOR_RECORD, target_animation_identity) == 8 && offsetof(REPLAY_ACTOR_RECORD, sample) == 12 && offsetof(REPLAY_ARENA, snapshots) == 600 * sizeof(REPLAY_ACTOR_WIRE_RECORD) && offsetof(REPLAY_ARENA, events) == 0x7A48 && offsetof(REPLAY_ARENA, ball_frames) == 0x7EF8 && sizeof(REPLAY_ARENA) == REPLAY_ARENA_BYTES && sizeof(REPLAY_EVENT) == 4 && offsetof(REPLAY_EVENT, kind) == 2 && offsetof(REPLAY_EVENT, actor) == 3 && 602 * sizeof(REPLAY_ACTOR_WIRE_RECORD) == 0x7A48 && REPLAY_ACTOR_FRAME_COUNT * sizeof(REPLAY_EVENT) == 0x7EF8 - 0x7A48 && REPLAY_BALL_RING_COUNT * sizeof(REPLAY_BALL_RECORD) == REPLAY_ARENA_BYTES - 0x7EF8 ? 1 : -1];

REPLAY_CONTROL_STATE replay_control;
// retain the evicted row for the inclusive 30-frame playback window
static REPLAY_BALL_RECORD replay_ball_oldest;

static REPLAY_ARENA *replay_storage(void)
{
    return (REPLAY_ARENA *)work_memory.replay.data;
}

static REPLAY_ACTOR_SAMPLE *replay_actor_frame(uint32 track, uint32 frame)
{
    return &replay_storage()->actor_frames[track][frame].sample;
}

static REPLAY_ACTOR_SAMPLE *replay_actor_snapshot(uint32 track)
{
    return &replay_storage()->snapshots[track].sample;
}

static REPLAY_EVENT *replay_event(uint32 frame)
{
    return &replay_storage()->events[frame];
}

uint32 replay_reset_control(sint32 mode)
{
    FUNCTION_MARKER(0x80031D0C, "SLUS_004.02");
    if (mode == 1)
        (replay_control.reset_marker = 0);
    else if (mode == 0)
        replay_control.stage_snapshot = 23;
    else if (mode == 2)
    {
        (replay_control.mode = 7);
        (replay_control.rec_frame = 0);
        (replay_control.play_step = 0);
        (replay_control.start_step = 0xFFFFFFFE);
        (replay_control.event_offset = 0);
        (replay_control.stop_requested = 0);
        (replay_control.available_frames = 0);
        replay_control.ball_rec_frame = 0;
        replay_control.ball_rec_count = 0;
    }
    if ((sint16)game_flow.scr == 6)
        (replay_control.mode = 0);
    return 0x800A0000;
}

uint32 replay_set_actor_cursor(const ACTOR_IDENTITY *actor)
{
    uint32 frame, val, result;
    FUNCTION_MARKER(0x80031DDC, "SLUS_004.02");
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    frame = (sint16)motion_playback_actor->frame;
    val = (replay_control.rec_frame - frame - 30) << 1;
    (replay_control.start_step = val);
    if ((sint32)val < 0)
    {
        val += 19200;
        (replay_control.start_step = val);
    }
    val = replay_control.start_step;
    result = (uint32)((sint32)val / 600) * 600;
    (replay_control.start_step = val - result);
    return result;
}

void replay_begin_playback(uint32 val)
{
    uint32 available, idx, cur, cursor, distance;
    REPLAY_FIGHTER_SNAPSHOT *dst;
    FUNCTION_MARKER(0x80031E48, "SLUS_004.02");
    available = replay_control.available_frames;
    if ((sint32)available < (sint32)val)
        val = available - 2;
    replay_control.stage_snapshot = stage_selection.stage;
    dst = replay_control.fighters;
    for (idx = 0; idx < 2; ++idx, ++dst)
    {
        dst->variant_key = (uint8)actor_identity[idx].variant_key;
        dst->motion_character = (uint8)actor_identity[idx].motion_character;
        dst->sound_character = actor_identity[idx].sound_character;
    }
    if (!val && ((sint32)replay_control.start_step) < 0)
    {
        cur = replay_control.rec_frame;
        (replay_control.mode = 5);
        cursor = cur * 2 - 320;
        (replay_control.start_step = cursor);
        if ((sint32)cursor < 0)
        {
            cursor = cur * 2 + 18880;
            (replay_control.start_step = cursor);
        }
        cursor = replay_control.start_step;
        (replay_control.start_step = (sint32)cursor % 600);
        attack_history_stop();
        return;
    }
    if ((sint32)val >= 299)
        val = 298;
    if (val)
    {
        cursor = replay_control.rec_frame - val;
        if ((sint32)cursor < 0)
            cursor += 19200;
        (replay_control.start_step = (uint32)((sint32)cursor % 300) * 2);
    }
    cursor = replay_control.start_step;
    cur = replay_control.rec_frame;
    distance = cur - ((sint32)cursor >> 1);
    if ((sint32)distance < 0)
        distance += 19200;
    distance = (sint32)distance % 300;
    if ((sint32)distance < 150 && ((sint32)replay_control.available_frames) >= 153)
        (replay_control.start_step = (cur - 150) * 2);
    if (match_control.session.mode == 7)
        (replay_control.start_step = (replay_control.rec_frame - 30) * 2);
    cursor = replay_control.start_step;
    if ((sint32)cursor < 0)
    {
        cursor += 19200;
        (replay_control.start_step = cursor);
    }
    cursor = replay_control.start_step;
    (replay_control.mode = 2);
    actor_pose_workspace.blend_hold_updates = (20);
    cursor = (sint32)cursor % 600;
    (replay_control.play_step = cursor);
    cur = replay_control.rec_frame;
    (replay_control.start_step = cursor);
    distance = cur - ((sint32)cursor >> 1);
    if ((sint32)distance < 0)
        distance += 19200;
    distance = (sint32)distance % 300;
    ground_effects_reset();
    particles_clear();
    attack_history_seek(distance);
    attack_history_stop();
}

void replay_reserved_hook(void)
{
    FUNCTION_MARKER(0x80032170, "SLUS_004.02");
}

uint32 replay_update(void)
{
    uint32 doubled;
    uint32 boundary;
    uint32 mode;
    uint32 state;
    uint32 val;
    FUNCTION_MARKER(0x80032178, "SLUS_004.02");
    doubled = replay_control.rec_frame << 1;
    mode = match_control.session.mode;
    boundary = doubled - 2;
    if (mode == 7)
    {
        if (match_control.session.variant.result.player[0].word == 3 && (sint32)match_control.session.variant.result.player[1].word >= 4)
            boundary = doubled - 32;
        if ((sint32)boundary < 0)
            boundary += 600;
    }
    if ((sint32)boundary < 0)
        boundary = 598;
    state = replay_control.mode;
    switch (state)
    {
        case 1:
        {
            uint32 old;
            if (frame_clock.i & 0x10)
                text_render_native(replay_banner, (uint32)7, (uint32)1, (uint32)244, (uint32)30);
            old = replay_control.play_step;
            (replay_control.play_step = old + 1);
            if (match_control.session.mode == 7)
            {
                sint32 cur = (match_control.session.variant.result.player[0].word);
                sint32 total = (match_control.session.variant.result.player[1].word);
                if (cur < total)
                    (replay_control.play_step = old + 2);
            }
            val = replay_control.play_step;
            if ((sint32)val < 0)
                (replay_control.play_step = val + 0x4B00);
            val = (((sint32)replay_control.play_step) % 600);
            (replay_control.play_step = val);
            if (val == boundary || replay_control.stop_requested)
                (replay_control.mode = 4);
            replay_dispatch_event();
            break;
        }
        case 2:
        {
            uint32 frame = (((sint32)replay_control.play_step) >> 1);
            uint32 actor;
            (replay_control.mode = 3);
            for (actor = 0; actor < 2; ++actor)
            {
                uint32 component;
                for (component = 0; component < 3; ++component)
                {
                    REPLAY_ACTOR_SAMPLE *dst = replay_actor_snapshot(actor);
                    const REPLAY_ACTOR_SAMPLE *src = replay_actor_frame(actor, frame);
                    val = actor_pose_root[actor].word[5 + component];
                    dst->pose_pos[component] = val;
                    val = src->pose_pos[component];
                    actor_pose_root[actor].word[5 + component] = (val);
                }
            }
            camera_init_approach_view(&actor_identity[0], &actor_identity[1]);
            actor_render_reset_attributes(&actor_identity[0]);
            actor_render_reset_attributes(&actor_identity[1]);
            break;
        }
        case 3:
            (replay_control.mode = 1);
            (replay_control.stop_requested = 0);
            break;
        case 4:
            (replay_control.mode = 5);
            actor_pose_workspace.blend_hold_updates = (20);
            actor_pose_clear_blend_progress();
            return 0;
        case 5:
        case 8:
            return 0;
        case 6:
        {
            uint32 old = replay_control.play_step;
            val = old + 2;
            (replay_control.play_step = val);
            if ((sint32)val < 0)
                (replay_control.play_step = old + 0x4B02);
            val = (((sint32)replay_control.play_step) % 600);
            (replay_control.play_step = val);
            if (val == boundary)
                (replay_control.boundary_marker = 0);
            replay_dispatch_event();
            break;
        }
        case 7:
        {
            uint32 old;
            val = replay_control.available_frames;
            if ((sint32)val <= 0x6FFFFFFF)
                (replay_control.available_frames = val + 1);
            old = replay_control.rec_frame;
            val = old + 1;
            (replay_control.rec_frame = val);
            if ((sint32)val < 0)
                (replay_control.rec_frame = old + 0x4B01);
            val = (((sint32)replay_control.rec_frame) % 300);
            (replay_control.rec_frame = val);
            replay_clear_event();
            return 0;
        }
        default:
            break;
    }
    return replay_control.mode;
}

uint32 replay_is_finished(void)
{
    FUNCTION_MARKER(0x800325BC, "SLUS_004.02");
    return replay_control.mode == 5;
}

uint32 replay_request_stop(void)
{
    FUNCTION_MARKER(0x800325D4, "SLUS_004.02");
    (replay_control.stop_requested = 1);
    return 1;
}

uint32 replay_update_pos(const ACTOR_IDENTITY *actor, REPLAY_ACTOR_TRACK track)
{
    uint32 side = (uint32)track;
    uint32 mode, frame, next_frame, odd, idx, val;
    REPLAY_ACTOR_SAMPLE *following;
    REPLAY_ACTOR_SAMPLE *rec;
    FUNCTION_MARKER(0x800325E4, "SLUS_004.02");
    ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    const ACTOR_IDENTITY *identity_actor = actor;
    mode = replay_control.mode;
    if (mode - 1 >= 7)
        return 0;
    if (mode == 2 || mode == 5)
        return 0x800329A0;
    if (mode == 3)
    {
        rec = replay_actor_snapshot(side);
        for (idx = 0; idx < 3; ++idx)
        {
            val = transform_actor->pos[idx];
            rec->pos[idx] = val;
        }
    }
    if (mode == 1 || mode == 3 || mode == 6)
    {
        frame = (((sint32)replay_control.play_step) >> 1);
        next_frame = frame + 1;
        if ((sint32)next_frame < 0)
            next_frame = frame + 19201;
        next_frame = ((sint32)next_frame % 300);
        rec = replay_actor_frame(side, frame);
        following = replay_actor_frame(side, next_frame);
        odd = replay_control.play_step & 1;
        for (idx = 0; idx < 3; ++idx)
        {
            val = rec->pose_pos[idx];
            if (odd)
            {
                val += following->pose_pos[idx];
                val = ((sint32)val / 2);
            }
            actor_pose_root[(uint32)(actor - actor_identity)].word[5 + idx] = (val);
        }
        if (replay_control.mode == 6 && replay_control.play_step == 2 && identity_actor->side == 1)
            camera_init_approach_view(&actor_identity[0], &actor_identity[1]);
    }
    else if (mode == 4)
    {
        hd_reseed_snapshots();
        rec = replay_actor_snapshot(side);
        for (idx = 0; idx < 3; ++idx)
        {
            val = rec->pose_pos[idx];
            actor_pose_root[(uint32)(actor - actor_identity)].word[5 + idx] = (val);
        }
    }
    else
    {
        frame = replay_control.rec_frame;
        rec = replay_actor_frame(side, frame);
        for (idx = 0; idx < 3; ++idx)
        {
            val = actor_pose_root[(uint32)(actor - actor_identity)].word[5 + idx];
            rec->pose_pos[idx] = val;
        }
        for (idx = 0; idx < 3; ++idx)
        {
            val = transform_actor->pos[idx];
            rec->pos[idx] = val;
        }
        return val;
    }
    for (idx = 0; idx < 3; ++idx)
    {
        val = rec->pos[idx];
        transform_actor->pos[idx] = (val);
    }
    return val;
}

uint32 replay_update_angles(REPLAY_ACTOR_TRACK track, uint16 *angles)
{
    uint32 side = (uint32)track;
    uint32 mode = replay_control.mode;
    uint32 frame, val;
    REPLAY_ACTOR_SAMPLE *rec;
    FUNCTION_MARKER(0x800329B8, "SLUS_004.02");
    if (mode - 1 >= 7)
        return 0;
    if (mode == 2 || mode == 5)
        return 0x80032B8C;
    if (mode == 3)
    {
        rec = replay_actor_snapshot(side);
        rec->angles[0] = angles[0];
        rec->angles[1] = angles[1];
        rec->angles[2] = angles[2];
    }
    if (mode == 1 || mode == 3 || mode == 6)
    {
        frame = (((sint32)replay_control.play_step) >> 1);
        rec = replay_actor_frame(side, frame);
    }
    else if (mode == 4)
    {
        rec = replay_actor_snapshot(side);
    }
    else
    {
        frame = replay_control.rec_frame;
        rec = replay_actor_frame(side, frame);
        rec->angles[0] = angles[0];
        rec->angles[1] = angles[1];
        val = angles[2];
        rec->angles[2] = val;
        return val;
    }
    angles[0] = rec->angles[0];
    angles[1] = rec->angles[1];
    val = rec->angles[2];
    angles[2] = val;
    return val;
}

uint32 replay_rec_actor(const ACTOR_IDENTITY *object, REPLAY_ACTOR_TRACK track)
{
    uint32 side = (uint32)track;
    uint32 frame;
    REPLAY_ACTOR_SAMPLE *dst;
    uint32 high;
    uint32 result;
    FUNCTION_MARKER(0x80032B94, "SLUS_004.02");
    const ACTOR_POSE_BLEND *blend_object = &actor_pose_blend[(uint32)(object - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_object = &actor_motion.playback[(uint32)(object - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(object - actor_identity)];
    if (replay_control.mode != 7)
        return 7;
    frame = replay_control.rec_frame;
    dst = replay_actor_frame(side, frame);
    REPLAY_ACTOR_RECORD *references = &replay_storage()->actor_frames[side][frame];

    references->animation_identity = actor_motion_animation_identity(&motion_playback_object->animation);
    references->src_animation_identity = actor_motion_animation_identity(&blend_object->src_animation);
    references->target_animation_identity = actor_motion_animation_identity(&blend_object->target_animation);
    dst->src_frame = (blend_object->src_frame);
    dst->target_frame = (blend_object->target_frame);
    dst->frame = (uint8)motion_playback_object->frame;
    dst->blend_duration = (uint8)blend_object->duration;
    high = (uint8)blend_object->mode;
    result = combat_object->pose_blending & 15;
    dst->blend_flags = (uint8)((high << 4) + result);
    return result;
}

uint32 replay_update_actor(const ACTOR_IDENTITY *object, REPLAY_ACTOR_TRACK track)
{
    uint32 side = (uint32)track;
    sint32 mode;
    REPLAY_ACTOR_SAMPLE *rec;
    uint32 high;
    uint32 val;
    uint32 frame;
    FUNCTION_MARKER(0x80032C74, "SLUS_004.02");
    ACTOR_POSE_BLEND *blend_object = &actor_pose_blend[(uint32)(object - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_object = &actor_motion.playback[(uint32)(object - actor_identity)];
    ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(object - actor_identity)];
    mode = (replay_control.mode);
    if (mode == 3)
    {
        rec = replay_actor_snapshot(side);
        REPLAY_ACTOR_RECORD *references = &replay_storage()->snapshots[side];

        references->animation_identity = actor_motion_animation_identity(&motion_playback_object->animation);
        references->src_animation_identity = actor_motion_animation_identity(&blend_object->src_animation);
        references->target_animation_identity = actor_motion_animation_identity(&blend_object->target_animation);
        rec->src_frame = (blend_object->src_frame);
        rec->target_frame = (blend_object->target_frame);
        rec->frame = (uint8)motion_playback_object->frame;
        rec->blend_duration = (uint8)blend_object->duration;
        high = (uint8)blend_object->mode;
        val = combat_object->pose_blending & 15;
        rec->blend_flags = (uint8)((high << 4) + val);
    }
    else if (mode != 1 && mode != 4 && mode != 6)
    {
        return 0x800A0000;
    }
    if (mode == 4)
    {
        rec = replay_actor_snapshot(side);
    }
    else
    {
        frame = (((sint32)replay_control.play_step) >> 1);
        rec = replay_actor_frame(side, frame);
    }
    const REPLAY_ACTOR_RECORD *references = mode == 4 ? &replay_storage()->snapshots[side] : &replay_storage()->actor_frames[side][frame];

    val = references->animation_identity;
    motion_playback_object->pose_animation = (ACTOR_ANIMATION_REFERENCE){{val}};
    motion_playback_object->animation = (ACTOR_ANIMATION_REFERENCE){{(val)}};
    blend_object->src_animation = (ACTOR_ANIMATION_REFERENCE){{references->src_animation_identity}};
    blend_object->target_animation = (ACTOR_ANIMATION_REFERENCE){{references->target_animation_identity}};
    blend_object->src_frame = (rec->src_frame);
    blend_object->target_frame = (rec->target_frame);
    motion_playback_object->frame = (rec->frame);
    blend_object->duration = (rec->blend_duration);
    val = rec->blend_flags;
    blend_object->mode = (val >> 4);
    val = rec->blend_flags & 15;
    combat_object->pose_blending = ((uint8)val);
    return val;
}

uint32 replay_update_flags(REPLAY_ACTOR_TRACK track, uint32 val)
{
    uint32 side, mode, frame, idx;
    REPLAY_ACTOR_SAMPLE *address;
    FUNCTION_MARKER(0x80032F04, "SLUS_004.02");
    side = (uint32)track;
    mode = replay_control.mode;
    switch (mode)
    {
        case 3:
            address = replay_actor_snapshot(side);
            address->flags = (uint8)val;
        case 1:
        case 6:
            frame = (((sint32)replay_control.play_step) >> 1);
            address = replay_actor_frame(side, frame);
            return address->flags;
        case 4:
            address = replay_actor_snapshot(side);
            return address->flags;
        case 7:
            idx = replay_control.rec_frame;
            address = replay_actor_frame(side, idx);
            address->flags = (uint8)val;
        default:
            return val;
    }
}

uint32 replay_update_channel(REPLAY_ACTOR_TRACK track, uint32 val, uint32 idx)
{
    uint32 side;
    uint32 mode;
    uint32 frame;
    REPLAY_ACTOR_SAMPLE *rec;
    FUNCTION_MARKER(0x80033084, "SLUS_004.02");
    side = (uint32)track;
    mode = replay_control.mode;
    if (mode == 3)
    {
        rec = replay_actor_snapshot(side);
        rec->tex_frame[idx] = (uint8)val;
    }
    if (mode == 1 || mode == 3 || mode == 6)
    {
        frame = (((sint32)replay_control.play_step) >> 1);
        rec = replay_actor_frame(side, frame);
        return rec->tex_frame[idx];
    }
    if (mode == 4)
    {
        rec = replay_actor_snapshot(side);
        return rec->tex_frame[idx];
    }
    if (mode == 7)
    {
        frame = replay_control.rec_frame;
        rec = replay_actor_frame(side, frame);
        rec->tex_frame[idx] = (uint8)val;
    }
    return val;
}

uint32 replay_update_amplitude(REPLAY_ACTOR_TRACK track, uint32 val)
{
    uint32 side = (uint32)track;
    uint32 mode, frame;
    REPLAY_ACTOR_SAMPLE *rec;
    FUNCTION_MARKER(0x80033210, "SLUS_004.02");
    mode = replay_control.mode;
    if (mode == 3)
    {
        rec = replay_actor_snapshot(side);
        rec->amplitude_half = (uint8)((sint32)val / 2);
    }
    if (mode == 1 || mode == 3 || mode == 6)
    {
        frame = (((sint32)replay_control.play_step) >> 1);
        rec = replay_actor_frame(side, frame);
        return (uint32)rec->amplitude_half << 1;
    }
    if (mode == 4)
    {
        rec = replay_actor_snapshot(side);
        return (uint32)rec->amplitude_half << 1;
    }
    if (mode == 7)
    {
        frame = replay_control.rec_frame;
        rec = replay_actor_frame(side, frame);
        rec->amplitude_half = (uint8)((sint32)val / 2);
    }
    return val;
}

uint32 replay_update_auxiliary_byte(REPLAY_ACTOR_TRACK track, uint32 val)
{
    uint32 side;
    uint32 mode;
    uint32 frame;
    REPLAY_ACTOR_SAMPLE *rec;
    FUNCTION_MARKER(0x800333AC, "SLUS_004.02");
    side = (uint32)track;
    mode = replay_control.mode;
    if (mode == 3)
    {
        rec = replay_actor_snapshot(side);
        rec->auxiliary = (uint8)val;
    }
    if (mode == 1 || mode == 3 || mode == 6)
    {
        frame = (((sint32)replay_control.play_step) >> 1);
        rec = replay_actor_frame(side, frame);
        return rec->auxiliary;
    }
    if (mode == 4)
    {
        rec = replay_actor_snapshot(side);
        return rec->auxiliary;
    }
    if (mode == 7)
    {
        frame = replay_control.rec_frame;
        rec = replay_actor_frame(side, frame);
        rec->auxiliary = (uint8)val;
    }
    return val;
}

uint32 replay_rec_event(uint32 kind, uint32 actor, uint32 val)
{
    uint32 frame;
    uint32 count;
    uint32 slot;
    REPLAY_EVENT *dst;
    FUNCTION_MARKER(0x8003352C, "SLUS_004.02");
    if (replay_control.mode != 7)
        return 7;
    frame = replay_control.rec_frame;
    count = replay_control.event_offset;
    slot = frame + count;
    if ((sint32)slot < 0)
        slot += 0x4B00;
    (replay_control.event_offset = count + 1);
    slot = ((sint32)slot % 300);
    if ((sint32)slot < 0)
        slot += REPLAY_ACTOR_FRAME_COUNT;
    dst = replay_event(slot);
    dst->kind = (uint8)kind;
    dst->actor = (uint8)actor;
    dst->val = (uint16)val;
    return slot << 2;
}

static uint32 replay_clear_event(void)
{
    uint32 countdown;
    uint32 val;
    REPLAY_EVENT *dst;
    FUNCTION_MARKER(0x800335E4, "SLUS_004.02");
    countdown = replay_control.event_offset;
    if ((sint32)countdown > 0)
        (replay_control.event_offset = countdown - 1);
    val = replay_control.rec_frame;
    val += replay_control.event_offset;
    if ((sint32)val < 0)
        val += 0x4B00;
    val = ((sint32)val % 300);
    if ((sint32)val < 0)
        val += REPLAY_ACTOR_FRAME_COUNT;
    dst = replay_event(val);
    dst->kind = 0;
    return val << 2;
}

static uint32 replay_dispatch_event(void)
{
    uint32 frame;
    const REPLAY_EVENT *rec;
    uint32 kind;
    FUNCTION_MARKER(0x8003368C, "SLUS_004.02");
    frame = replay_control.play_step;
    if (frame & 1)
        return 1;
    frame = ((sint32)frame >> 1);
    rec = replay_event(frame);
    kind = rec->kind;
    if (kind == 1)
        return sound_rec_common_event(rec->val);
    if (kind == 2)
    {
        uint32 actor = rec->actor;
        uint32 val = rec->val;
        sint32 character = actor_identity[actor].sound_character;
        return sound_rec_voice_event(actor, character, val);
    }
    if (kind == 3)
    {
        uint32 actor = rec->actor;
        uint32 val = rec->val;
        return sound_rec_effect_event(actor, val);
    }
    return 3;
}

uint32 replay_is_even_step(void)
{
    FUNCTION_MARKER(0x80033788, "SLUS_004.02");
    return (replay_control.play_step ^ 1) & 1;
}

static REPLAY_BALL_RECORD *replay_ball_rec(sint32 frame)
{
    XASSERT(frame >= 0 && frame < REPLAY_BALL_RING_COUNT);
    return &replay_storage()->ball_frames[frame];
}

uint32 replay_update_ball(void)
{
    uint32 mode;
    REPLAY_BALL_RECORD *rec;
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 fourth;
    uint32 val;
    uint32 state;
    sint32 frame;

    FUNCTION_MARKER(0x800337A0, "SLUS_004.02");
    mode = replay_control.mode;
    if (mode == 7)
    {
        XASSERT(replay_control.rec_frame < REPLAY_ACTOR_FRAME_COUNT);
        frame = ((sint32)replay_control.rec_frame) % REPLAY_BALL_RING_COUNT;
        rec = replay_ball_rec(frame);
        if (!replay_control.ball_rec_count || replay_control.ball_rec_frame != replay_control.rec_frame)
        {
            if (replay_control.ball_rec_count && (replay_control.ball_rec_frame + 1) % REPLAY_ACTOR_FRAME_COUNT != replay_control.rec_frame)
                replay_control.ball_rec_count = 0;
            if (replay_control.ball_rec_count >= REPLAY_BALL_RING_COUNT)
                replay_ball_oldest = *rec;
            if (replay_control.ball_rec_count <= REPLAY_BALL_RING_COUNT)
                ++replay_control.ball_rec_count;
            replay_control.ball_rec_frame = replay_control.rec_frame;
        }
        first = ball_control.motion.pos[0];
        second = ball_control.motion.pos[1];
        third = ball_control.motion.pos[2];
        fourth = ball_shared_resource_fields()->pos_tail;
        rec->pos[0] = first;
        rec->pos[1] = second;
        rec->pos[2] = third;
        rec->pos_tail = fourth;
        val = ((uint32)ball_control.rotation.x | ((uint32)ball_control.rotation.y << 16));
        rec->rotation_xy = val;
        first = (uint32)ball_control.deform.rotation.x | ((uint32)ball_control.deform.rotation.y << 16);
        second = (uint32)ball_control.deform.rotation.z | ((uint32)ball_shared_resource_fields()->rotation_tail << 16);
        rec->deform_x = (uint16)first;
        rec->deform_y = (uint16)(first >> 16);
        rec->deform_z = (uint16)second;
        rec->deform_tail = (uint16)(second >> 16);
        val = ball_shared_resource_fields()->appearance;
        rec->appearance = (uint8)val;
        val = ball_control.gameplay.phase_val;
        rec->phase_val = (uint8)val;
        val = ball_control.deform.amount;
        rec->deform_amount = (uint16)val;
        return val;
    }
    if (mode != 1 && mode != 3)
        return (sint32)mode < 4 ? 1 : 7;
    XASSERT(replay_control.rec_frame < REPLAY_ACTOR_FRAME_COUNT && replay_control.play_step < REPLAY_ACTOR_FRAME_COUNT * 2);
    uint32 age = (replay_control.rec_frame + REPLAY_ACTOR_FRAME_COUNT - (replay_control.play_step >> 1)) % REPLAY_ACTOR_FRAME_COUNT;
    XASSERT(age < replay_control.ball_rec_count && replay_control.ball_rec_frame == replay_control.rec_frame);
    frame = (((sint32)replay_control.play_step) >> 1) % REPLAY_BALL_RING_COUNT;
    rec = age == REPLAY_BALL_RING_COUNT && replay_control.ball_rec_count > REPLAY_BALL_RING_COUNT && replay_control.ball_rec_frame == replay_control.rec_frame ? &replay_ball_oldest : replay_ball_rec(frame);
    first = rec->pos[0];
    second = rec->pos[1];
    third = rec->pos[2];
    fourth = rec->pos_tail;
    ball_control.motion.pos[0] = (first);
    ball_control.motion.pos[1] = (second);
    ball_control.motion.pos[2] = (third);
    ball_shared_resource_fields()->pos_tail = fourth;
    val = rec->rotation_xy;
    ball_control.rotation.x = (uint16)val;
    ball_control.rotation.y = (uint16)(val >> 16);
    first = (uint32)rec->deform_x | ((uint32)rec->deform_y << 16);
    second = (uint32)rec->deform_z | ((uint32)rec->deform_tail << 16);
    ball_control.deform.rotation.x = (uint16)first;
    ball_control.deform.rotation.y = (uint16)(first >> 16);
    ball_control.deform.rotation.z = (uint16)second;
    ball_shared_resource_fields()->rotation_tail = (uint16)(second >> 16);
    val = rec->appearance;
    ball_shared_resource_fields()->appearance = (uint8)val;
    val = rec->phase_val;
    ball_control.gameplay.phase_val = (uint8)val;
    val = rec->deform_amount;
    ball_control.deform.amount = (uint16)val;
    state = rec->appearance;
    if (state == 7)
        return effects_spawn_ball_variant(1, 0);
    if (state < 8)
    {
        if (state == 6)
            return effects_spawn_ball_variant(0, 0);
        return 6;
    }
    if (state == 9)
        return effects_spawn_ball_variant(0, 1);
    return 9;
}

uint32 replay_reserved_storage_size(void)
{
    FUNCTION_MARKER(0x80031D04, "SLUS_004.02");
    return 0x8330;
}

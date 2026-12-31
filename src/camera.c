#include <string.h>
#include <math.h>

#include "camera.h"
#include "game_functions.h"
#include "hd.h"

static uint32 camera_blend_intro(void);
static uint32 camera_blend_views(void);
static void camera_clear_track_state(void);
static void camera_select_relative_action(uint32 direction, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
static void camera_prepare_action(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
static uint32 camera_start_track(uint32 data);
static void camera_clear_track_key(void);
static uint32 camera_update_scripted_track(void);
static void camera_bind_actor_anchors(void);
static void camera_copy_view(CAMERA_VIEW *destination, uint32 index);
static void camera_snapshot_view(uint32 index);
static void camera_fit_view(uint32 pitch, uint32 yaw, uint32 reset, uint32 distance, uint32 camera_index);
static void camera_update_ordinary(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 mode, uint32 distance);
static void camera_build_view(CAMERA_VIEW *camera, uint32 x, uint32 y, uint32 z, uint32 target_x, uint32 target_y, uint32 target_z, sint32 distance);
static void camera_blend_pair(uint32 x0, uint32 y0, uint32 z0, uint32 pitch0, uint32 yaw0, uint32 focal0, uint32 x1, uint32 y1, uint32 z1, uint32 pitch1, uint32 yaw1, uint32 focal1, uint32 weight);
static uint32 camera_offset_pos(uint32 x, uint32 y, uint32 z, uint32 pitch, uint32 yaw, CAMERA_ANCHOR *output);
static void camera_update_actor_samples(const ACTOR_IDENTITY *actor0, const ACTOR_IDENTITY *actor1, uint32 force);
static uint32 camera_actor_heading(const ACTOR_IDENTITY *actor0, const ACTOR_IDENTITY *actor1);
static uint32 camera_choose_return_duration(void);
static void camera_update_view_cycle(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
static uint32 camera_update_finish_view(const ACTOR_IDENTITY *actor, uint32 defeated);
static uint32 camera_begin_result_view(const ACTOR_IDENTITY *actor);
static uint32 camera_update_result_view(void);
static uint32 camera_init_result_follow(const ACTOR_IDENTITY *actor);
static uint32 camera_update_result_drift(const ACTOR_IDENTITY *actor);
static uint32 camera_init_result_drift(const ACTOR_IDENTITY *actor);
static uint32 camera_update_result_follow(const ACTOR_IDENTITY *actor);
static void camera_clear_track_samples(void);
static uint32 camera_update_actor_action_track(uint32 camera, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 incoming_heading, uint32 incoming_result);

CAMERA_STATE camera_state;

typedef struct CAMERA_RENDER_STATE
{
    VECTORF eye, target, angles, velocity;
    uint32 active;
} CAMERA_RENDER_STATE;

static CAMERA_RENDER_STATE camera_render;

int camera_render_pose(VECTORF *angles, VECTORF *position)
{
    if (!camera_render.active)
        return 0;
    *angles = camera_render.angles;
    *position = camera_render.eye;
    return 1;
}

static VECTORF camera_render_root(const ACTOR_IDENTITY *actor)
{
    const uint32 *pose = actor_pose_root[(uint32)(actor - actor_identity)].word;

    return (VECTORF){(float)(sint32)pose[5], (float)(sint32)pose[6], (float)(sint32)pose[7]};
}

static VECTORF camera_render_aim(const VECTORF *eye, const VECTORF *target)
{
    float x = target->vx - eye->vx, y = target->vy - eye->vy, z = target->vz - eye->vz;

    return (VECTORF){atan2f(y, sqrtf(x * x + z * z)), atan2f(z, x) - RAD12 * 1024.0f, 0.0f};
}

static float camera_render_angle_step(float before, float current, float divisor)
{
    float turn = RAD12 * 4096.0f, delta = current - before;

    delta -= floorf((delta + turn * 0.5f) / turn) * turn;
    return before + delta / divisor;
}

static VECTORF camera_render_actor_aim(const ACTOR_IDENTITY *actor)
{
    VECTORF target = camera_render_root(actor);
    VECTORF aim = camera_render_aim(&camera_render.eye, &target);

    target.vy = (float)(sint32)actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[6] - 290.0f;
    VECTORF upper = camera_render_aim(&camera_render.eye, &target);
    float bound = upper.vx + RAD12 * (4004.0f / 64.0f);

    if (aim.vx > bound)
        aim.vx = bound;
    target.vy = 0.0f;
    VECTORF ground = camera_render_aim(&camera_render.eye, &target);

    bound = ground.vx - RAD12 * (6917.0f / 64.0f);
    if (aim.vx > bound)
        aim.vx = bound;
    if ((sint16)camera_state.track_policy && aim.vx < 0.0f)
        aim.vx = 0.0f;
    return aim;
}

static void camera_render_result_begin(const ACTOR_IDENTITY *actor)
{
    const CAMERA_TRANSFORM *view = &camera_state.result_view[camera_state.result_view_variant != 0].transform;

    camera_render.eye = (VECTORF){(float)view->data.pos.x, (float)view->data.pos.y, (float)view->data.pos.z};
    camera_render.angles = camera_render_actor_aim(actor);
    float heading = RAD12 * (1024.0f - (float)(sint16)actor_transform[(uint32)(actor - actor_identity)].angle[1] / 16.0f);

    camera_render.velocity = (VECTORF){-8.0f * cosf(heading), 0.0f, -8.0f * sinf(heading)};
}

static void camera_render_result_step(const ACTOR_IDENTITY *actor)
{
    VECTORF target = camera_render_root(actor);
    sint32 drift = camera_state.result_view_variant != 0;

    camera_render.active = 1;
    if (drift)
    {
        camera_render.eye.vx += camera_render.velocity.vx;
        camera_render.eye.vz += camera_render.velocity.vz;
    }
    float x = target.vx - camera_render.eye.vx, y = target.vy - camera_render.eye.vy, z = target.vz - camera_render.eye.vz;
    float distance = sqrtf(x * x + y * y + z * z);

    if (drift && distance < 2308.0f)
    {
        float horizontal = sqrtf(x * x + z * z);

        if (horizontal > 0.0f)
        {
            float amount = (2308.0f - distance) / (horizontal * 16.0f);

            camera_render.eye.vx -= x * amount;
            camera_render.eye.vz -= z * amount;
        }
    }
    else if (!drift && distance > 2513.0f)
    {
        camera_render.eye.vx += x * (8.0f / distance);
        camera_render.eye.vy += y * (8.0f / distance);
        camera_render.eye.vz += z * (8.0f / distance);
    }
    VECTORF aim = camera_render_actor_aim(actor);

    camera_render.angles.vx = camera_render_angle_step(camera_render.angles.vx, aim.vx, 32.0f);
    camera_render.angles.vy = camera_render_angle_step(camera_render.angles.vy, aim.vy, drift ? 16.0f : 32.0f);
    if (drift && camera_render.angles.vx > 0.0f)
    {
        float bound = -7500.0f * sinf(camera_render.angles.vx);

        if (bound < camera_render.eye.vy)
            camera_render.eye.vy += (bound - camera_render.eye.vy) / 16.0f;
    }
}

static void camera_render_finish_step(const ACTOR_IDENTITY *actor)
{
    VECTORF root = camera_render_root(actor);
    float x = camera_render.target.vx - camera_render.eye.vx, z = camera_render.target.vz - camera_render.eye.vz;
    float distance = sqrtf(x * x + z * z);

    if (distance > ((sint16)actor->motion_character == 11 ? 6282.0f : 3664.0f))
    {
        camera_render.eye.vx += x * (2.0f / distance);
        camera_render.eye.vz += z * (2.0f / distance);
    }
    root.vy = (float)(sint32)actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[6];
    camera_render.target.vx += (root.vx - camera_render.target.vx) * (6.0f / 128.0f);
    camera_render.target.vy += (root.vy - camera_render.target.vy) * (6.0f / 128.0f);
    camera_render.target.vz += (root.vz - camera_render.target.vz) * (6.0f / 128.0f);
    if ((sint16)camera_state.track_policy == 2 && camera_render.target.vy > camera_render.eye.vy + 400.0f)
        camera_render.target.vy = camera_render.eye.vy + 400.0f;
    camera_render.angles = camera_render_aim(&camera_render.eye, &camera_render.target);
    camera_render.active = 1;
}

typedef struct CAMERA_ACTION_PROFILE
{
    sint16 action_ticks;
    sint16 return_ticks;
    sint16 distance[4];
    sint16 angle[4];
} CAMERA_ACTION_PROFILE;

static const sint16 camera_track_kinds[30] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30};

static const sint16 camera_return_prefix[2] = {-32762, -32762};

static const CAMERA_ACTION_PROFILE camera_action_profiles[30] = {
    {35, 35, {0, 0, 0, 0},             {341, 341, 341, 341}    },
    {35, 35, {0, 0, 0, 0},             {682, 682, 682, 682}    },
    {35, 35, {0, 0, 0, 0},             {0, 0, 0, 0}            },
    {35, 35, {0, 0, 0, 0},             {-341, -341, -341, -341}},
    {35, 35, {0, 0, 0, 0},             {-682, -682, -682, -682}},
    {35, 35, {-102, -102, -102, -102}, {341, 341, 341, 341}    },
    {35, 35, {-102, -102, -102, -102}, {682, 682, 682, 682}    },
    {35, 35, {-102, -102, -102, -102}, {0, 0, 0, 0}            },
    {35, 35, {-102, -102, -102, -102}, {-341, -341, -341, -341}},
    {35, 35, {-102, -102, -102, -102}, {-682, -682, -682, -682}},
    {35, 35, {113, 284, 455, 341},     {341, 341, 341, 341}    },
    {35, 35, {113, 284, 455, 341},     {682, 682, 682, 682}    },
    {35, 35, {113, 284, 455, 341},     {0, 0, 0, 0}            },
    {35, 35, {113, 284, 455, 341},     {-341, -341, -341, -341}},
    {35, 35, {113, 284, 455, 341},     {-682, -682, -682, -682}},
    {1,  1,  {0, 0, 0, 0},             {341, 341, 341, 341}    },
    {1,  1,  {0, 0, 0, 0},             {682, 682, 682, 682}    },
    {1,  1,  {0, 0, 0, 0},             {0, 0, 0, 0}            },
    {1,  1,  {0, 0, 0, 0},             {-341, -341, -341, -341}},
    {1,  1,  {0, 0, 0, 0},             {-682, -682, -682, -682}},
    {1,  1,  {-102, -102, -102, -102}, {341, 341, 341, 341}    },
    {1,  1,  {-102, -102, -102, -102}, {682, 682, 682, 682}    },
    {1,  1,  {-102, -102, -102, -102}, {0, 0, 0, 0}            },
    {1,  1,  {-102, -102, -102, -102}, {-341, -341, -341, -341}},
    {1,  1,  {-102, -102, -102, -102}, {-682, -682, -682, -682}},
    {1,  1,  {113, 284, 455, 341},     {341, 341, 341, 341}    },
    {1,  1,  {113, 284, 455, 341},     {682, 682, 682, 682}    },
    {1,  1,  {113, 284, 455, 341},     {0, 0, 0, 0}            },
    {1,  1,  {113, 284, 455, 341},     {-341, -341, -341, -341}},
    {1,  1,  {113, 284, 455, 341},     {-682, -682, -682, -682}},
};

typedef struct CAMERA_TRACK_CHOICE
{
    uint16 type;
    uint16 threshold;
    uint32 track;
} CAMERA_TRACK_CHOICE;

typedef char CAMERA_TRACK_CHOICE_LAYOUT[(sizeof(CAMERA_TRACK_CHOICE) == 8 && offsetof(CAMERA_TRACK_CHOICE, track) == 4) ? 1 : -1];

typedef struct CAMERA_TRACK_CHOICE_INPUT
{
    ACTOR_RESOURCE_INPUT bytes;
    uint32 byte_offset;
    int builtin;
} CAMERA_TRACK_CHOICE_INPUT;

static CAMERA_TRACK_CHOICE_INPUT camera_track_choice_input(uint32 category, uint32 side);

static const CAMERA_TRACK_CHOICE camera_track_choices[53] = {
    {0,     4096,  4096      },
    {1,     4095,  15        },
    {0,     4096,  4096      },
    {1,     2047,  20        },
    {1,     4095,  21        },
    {0,     4096,  4096      },
    {1,     2047,  25        },
    {1,     4095,  26        },
    {0,     4096,  4096      },
    {1,     4095,  15        },
    {0,     4096,  4096      },
    {1,     2047,  20        },
    {1,     4095,  25        },
    {0,     4096,  4096      },
    {1,     4095,  15        },
    {0,     4096,  4096      },
    {1,     3185,  20        },
    {1,     4095,  15        },
    {0,     4096,  4096      },
    {1,     1365,  25        },
    {1,     4095,  15        },
    {0,     4096,  4096      },
    {1,     2047,  25        },
    {1,     4095,  26        },
    {0,     4096,  4096      },
    {1,     2047,  25        },
    {1,     4095,  26        },
    {0,     4096,  4096      },
    {1,     2047,  25        },
    {1,     4095,  26        },
    {0,     4096,  4096      },
    {1,     2047,  25        },
    {1,     4095,  26        },
    {0,     4096,  4096      },
    {1,     2047,  25        },
    {1,     4095,  26        },
    {0,     0,     0         },
    {60,    0,     2147631564},
    {16844, 32770, 2147631564},
    {17004, 32770, 60        },
    {16876, 32770, 2147631596},
    {16876, 32770, 2147631724},
    {30,    0,     2147631628},
    {16908, 32770, 2147631628},
    {17004, 32770, 60        },
    {16812, 32770, 2147631532},
    {16908, 32770, 2147631724},
    {60,    0,     2147631692},
    {16972, 32770, 2147631692},
    {17004, 32770, 0         },
    {0,     0,     58036     },
    {375,   59536, 24582000  },
    {0,     59536, 375       },
};

static int camera_read_track_choice(const CAMERA_TRACK_CHOICE_INPUT *input, CAMERA_TRACK_CHOICE *result)
{
    uint32 offset = input->byte_offset;

    if (input->builtin)
    {
        uint32 idx;
        CAMERA_TRACK_CHOICE choice;

        if (offset == 0xFFFFFFF8u)
        {
            *result = (CAMERA_TRACK_CHOICE){0, 0, camera_state.vertical_fit_offset};
            return 1;
        }
        XASSERT(offset < sizeof(camera_track_choices) && !(offset & 7));
        if (offset >= sizeof(camera_track_choices) || (offset & 7))
            return 0;
        idx = offset / 8;
        choice = camera_track_choices[idx];
        switch (idx)
        {
            case 37:
                choice.type = camera_hit_weights.cumulative[0];
                break;
            case 39:
                choice.track = (choice.track & 0xFFFF0000u) | camera_hit_weights.cumulative[1];
                break;
            case 42:
                choice.type = camera_hit_weights.cumulative[2];
                break;
            case 44:
                choice.track = (choice.track & 0xFFFF0000u) | camera_hit_weights.cumulative[3];
                break;
            case 47:
                choice.type = camera_hit_weights.cumulative[4];
                break;
            case 49:
                choice.track = camera_hit_weights.ready;
                break;
            default:
                break;
        }
        *result = choice;
        return 1;
    }
    XASSERT(input->bytes.data != NULL && offset <= input->bytes.size && sizeof(*result) <= input->bytes.size - offset);
    if (!input->bytes.data || offset > input->bytes.size || sizeof(*result) > input->bytes.size - offset)
        return 0;
    memcpy(result, input->bytes.data + offset, sizeof(*result));
    return 1;
}

static uint32 camera_choose_track(uint32 category, uint32 alternate, uint32 side, uint32 *sel)
{
    uint32 random_val, idx = 0, result;
    CAMERA_TRACK_CHOICE_INPUT input;
    CAMERA_TRACK_CHOICE choice;
    FUNCTION_MARKER(0x80067260, "SLUS_004.02");
    random_val = (uint32)randPSX() & 0xFFF;
    if ((sint32)category <= 0)
        category = 1;
    if (match_control.session.mode == 5 || category - 25 < 18)
        return 0xFFFFFFFF;
    input = camera_track_choice_input(category, side);
    if (!camera_read_track_choice(&input, &choice))
        return 0xFFFFFFFF;
    while (choice.threshold < random_val)
    {
        input.byte_offset += 8;
        if (!camera_read_track_choice(&input, &choice))
            return 0xFFFFFFFF;
        ++idx;
    }
    *sel = idx;
    camera_state.mirror_track = (uint16)0;
    result = choice.track;
    if (choice.type != 1 && alternate)
    {
        CAMERA_TRACK_CHOICE next;
        input.byte_offset += 8;
        if (!camera_read_track_choice(&input, &next))
            return 0xFFFFFFFF;
        if (!next.type || choice.threshold < next.threshold)
            camera_state.mirror_track = (uint16)1;
        else
            result = next.track;
    }
    if ((sint32)result < 0 && result != 0xFFFFFFFF)
    {
        result = (result & 0xFFFF) + actor_motion.banks[side].header->wire->sections[MOTION_RESOURCE_CAMERA_TRACKS];
    }
    return result;
}

static uint32 camera_choose_sequence_track(uint32 mode, uint32 idx, uint32 side, uint32 category)
{
    uint32 sel;
    FUNCTION_MARKER(0x80067070, "SLUS_004.02");
    if (!mode)
    {
        side = 0;
        category = (idx << 1) + 43;
    }
    else if (mode == 1)
    {
        if (idx)
            return 0;
        category = 75;
        if ((sint16)actor_identity[0].motion_character == 14)
            side = 0;
        else if ((sint16)actor_identity[1].motion_character == 14)
            side = 1;
    }
    return camera_choose_track(category, 0, side, &sel);
}

static uint32 camera_resolve_action_track(const ACTOR_IDENTITY *actor)
{
    uint32 category, result;
    CAMERA_TRACK_CHOICE_INPUT input;
    ACTOR_ANIMATION_REFERENCE animation;
    CAMERA_TRACK_CHOICE choice;
    sint32 identity, alternate, selection;
    FUNCTION_MARKER(0x800673E4, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    animation = motion_playback_actor->animation;
    identity = identity_actor->side;
    category = ((uint8)animation_record_field(actor_motion_animation_view(&animation), flags));
    alternate = (sint16)camera_state.action_dir;
    input = camera_track_choice_input(category, identity);
    if (input.builtin)
        input.byte_offset += 8;
    selection = (sint16)camera_state.track_selection;
    camera_state.mirror_track = (uint16)0;
    input.byte_offset += (uint32)selection * 8;
    if (!camera_read_track_choice(&input, &choice))
        return 0xFFFFFFFF;
    result = choice.track;
    if (choice.type != 1 && alternate)
    {
        CAMERA_TRACK_CHOICE next;
        input.byte_offset += 8;
        if (!camera_read_track_choice(&input, &next))
            return 0xFFFFFFFF;
        if (!next.type || choice.threshold < next.threshold)
            camera_state.mirror_track = (uint16)1;
        else
            result = next.track;
    }
    if ((sint32)result < 0 && result != 0xFFFFFFFF)
    {
        result = (result & 0xFFFF) + actor_motion.banks[(uint32)identity].header->wire->sections[MOTION_RESOURCE_CAMERA_TRACKS];
    }
    return result;
}

static uint32 camera_classify_track(uint32 idx)
{
    FUNCTION_MARKER(0x800674E0, "SLUS_004.02");
    if (idx < 30)
        return camera_track_kinds[idx];
    if ((sint32)idx < 0 && idx <= 0x87FFFFFF)
        return 0xFFFFFFFF;
    return 0;
}

static uint32 camera_select_actor_track(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 owner, uint32 dir)
{
    const ACTOR_IDENTITY *chosen = owner ? opponent : actor;
    uint32 sequence;
    uint32 selection;
    ACTOR_ANIMATION_REFERENCE animation;
    uint32 category;
    sint32 kind;
    sint32 duration;

    FUNCTION_MARKER(0x800676A0, "SLUS_004.02");
    if (camera_state.track_key != 0xFFFFFFFF)
    {
        camera_reset();
        return 0xFFFFFFFF;
    }
    animation = actor_motion.playback[(uint32)(chosen - actor_identity)].animation;
    category = ((uint8)animation_record_field(actor_motion_animation_view(&animation), flags));
    selection = camera_state.track_selection;
    sequence = camera_choose_track(category, dir, owner, &selection);
    camera_state.track_key = (sequence);
    camera_state.track_selection = (uint16)selection;
    if (sequence == 0xFFFFFFFF)
        return 0xFFFFFFFF;
    if (sequence < 30)
        kind = camera_track_kinds[sequence];
    else
        kind = (sint32)sequence < 0 && sequence <= 0x87FFFFFF ? -1 : 0;
    camera_state.track_kind = (sint16)((uint32)kind);
    if (kind < 0)
    {
        animation = actor_motion.playback[(uint32)(chosen - actor_identity)].animation;
        camera_state.short_track = (uint16)0;
        camera_state.track_animation_identity = actor_motion_animation_identity(&animation);
        return 0;
    }
    if (!kind)
        return 0xFFFFFFFF;
    sequence = camera_state.track_key;
    if (sequence < 30)
        kind = camera_track_kinds[sequence] - 1;
    else
        kind = (sint32)sequence < 0 && sequence <= 0x87FFFFFF ? -2 : -1;
    duration = camera_action_profiles[(uint32)kind].action_ticks;
    animation = actor_motion.playback[(uint32)(chosen - actor_identity)].animation;
    camera_state.track_animation_identity = actor_motion_animation_identity(&animation);
    camera_state.short_track = (uint16)(duration < 2);
    return duration;
}

static uint32 camera_reselect_actor_track(const ACTOR_IDENTITY *actor, uint32 state)
{
    ACTOR_ANIMATION_REFERENCE animation;
    uint32 category;
    uint32 sequence;
    uint32 selection;
    uint32 owner;
    sint32 kind;
    sint32 duration;

    FUNCTION_MARKER(0x8006782C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    if (camera_state.track_key == 0xFFFFFFFF)
    {
        camera_reset();
        return 0xFFFFFFFF;
    }
    animation = motion_playback_actor->animation;
    owner = identity_actor->side;
    category = ((uint8)animation_record_field(actor_motion_animation_view(&animation), flags));
    selection = camera_state.track_selection;
    sequence = camera_choose_track(category, state, owner, &selection);
    camera_state.track_key = (sequence);
    camera_state.track_selection = (uint16)selection;
    if (sequence == 0xFFFFFFFF)
        return 0xFFFFFFFF;
    if (sequence < 30)
        kind = camera_track_kinds[sequence];
    else
        kind = (sint32)sequence < 0 && sequence <= 0x87FFFFFF ? -1 : 0;
    camera_state.track_kind = (sint16)((uint32)kind);
    if (kind < 0)
    {
        animation = motion_playback_actor->animation;
        camera_state.short_track = (uint16)0;
        camera_state.track_animation_identity = actor_motion_animation_identity(&animation);
        return 0;
    }
    if (!kind)
        return 0xFFFFFFFF;
    sequence = camera_state.track_key;
    if (sequence < 30)
        kind = camera_track_kinds[sequence] - 1;
    else
        kind = (sint32)sequence < 0 && sequence <= 0x87FFFFFF ? -2 : -1;
    duration = camera_action_profiles[(uint32)kind].action_ticks;
    camera_state.short_track = (uint16)(duration < 2);
    return duration;
}

static uint32 camera_choose_action_offsets(uint32 idx, uint32 *distance, uint32 *angle)
{
    uint32 random;
    const CAMERA_ACTION_PROFILE *profile;
    uint32 val;
    sint32 mode;
    FUNCTION_MARKER(0x80067AFC, "SLUS_004.02");
    random = randPSX();
    profile = &camera_action_profiles[idx];
    val = (uint32)profile->distance[random & 3] << 5;
    *distance = val;
    random = randPSX();
    val = (uint32)profile->angle[random & 3] << 6;
    *angle = val;
    if ((sint32)*distance < 0 && (sint16)camera_state.track_policy == 2)
        *distance = 0;
    mode = (sint16)camera_state.track_policy;
    if (!mode)
        return 0;
    val = ((sint32)*distance / 2);
    *distance = val;
    return val;
}

enum
{
    CAMERA_INTRO_ORIGIN = 9,
    CAMERA_INTRO_OFFSET_COUNT = 20
};

typedef struct CAMERA_INTRO_OFFSET
{
    sint16 x, y, z;
} CAMERA_INTRO_OFFSET;

static const CAMERA_INTRO_OFFSET camera_intro_offsets[CAMERA_INTRO_OFFSET_COUNT] = {
    {-32766, 16908,  -32766},
    {17004,  -32766, 60    },
    {0,      16812,  -32766},
    {16812,  -32766, 16908 },
    {-32766, 17004,  -32766},
    {60,     0,      16972 },
    {-32766, 16972,  -32766},
    {16972,  -32766, 17004 },
    {-32766, 0,      0     },
    {0,      0,      -7500 },
    {0,      375,    -6000 },
    {6000,   375,    0     },
    {-6000,  375,    0     },
    {11250,  0,      0     },
    {-11250, 0,      0     },
    {9000,   0,      7500  },
    {-9000,  0,      7500  },
    {7500,   -6000,  -3750 },
    {-7500,  -6000,  -3750 },
    {0,      0,      3750  },
};

static const uint16 camera_cycle_phases[7] = {9, 586, 301, 10, 20, 30, 40};

typedef struct CAMERA_HIT_GROUP
{
    uint32 first, count;
} CAMERA_HIT_GROUP;

typedef struct CAMERA_HIT_RULE
{
    sint16 character, action, selection;
} CAMERA_HIT_RULE;

CAMERA_HIT_WEIGHT_STATE camera_hit_weights;
const CAMERA_HIT_WEIGHT_STATE camera_hit_weight_defaults = {
    {60, 60, 30, 60, 60},
    0
};

static const ACTOR_AI_CHARACTER_CONFIG camera_actor_ai_configs[42] = {
    {
     {0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
     },
    {
     {0x0000, 0x0000, 0x0000, 0x1000, 0x1000, 0x0000},
     },
    {
     {0x0001, 0x0FFF, 0x000F, 0x0000, 0x0000, 0x1000},
     },
    {
     {0x1000, 0x0000, 0x0001, 0x07FF, 0x0014, 0x0000},
     },
    {
     {0x0001, 0x0FFF, 0x0015, 0x0000, 0x0000, 0x1000},
     },
    {
     {0x1000, 0x0000, 0x0001, 0x07FF, 0x0019, 0x0000},
     },
    {
     {0x0001, 0x0FFF, 0x001A, 0x0000, 0x0000, 0x1000},
     },
    {
     {0x1000, 0x0000, 0x0001, 0x0FFF, 0x000F, 0x0000},
     },
    {
     {0x0000, 0x1000, 0x1000, 0x0000, 0x0001, 0x07FF},
     },
    {
     {0x0014, 0x0000, 0x0001, 0x0FFF, 0x0019, 0x0000},
     },
    {
     {0x0000, 0x1000, 0x1000, 0x0000, 0x0001, 0x0FFF},
     },
    {
     {0x000F, 0x0000, 0x0000, 0x1000, 0x1000, 0x0000},
     },
    {
     {0x0001, 0x0C71, 0x0014, 0x0000, 0x0001, 0x0FFF},
     },
    {
     {0x000F, 0x0000, 0x0000, 0x1000, 0x1000, 0x0000},
     },
    {
     {0x0001, 0x0555, 0x0019, 0x0000, 0x0001, 0x0FFF},
     },
    {
     {0x000F, 0x0000, 0x0000, 0x1000, 0x1000, 0x0000},
     },
    {
     {0x0001, 0x07FF, 0x0019, 0x0000, 0x0001, 0x0FFF},
     },
    {
     {0x001A, 0x0000, 0x0000, 0x1000, 0x1000, 0x0000},
     },
    {
     {0x0001, 0x07FF, 0x0019, 0x0000, 0x0001, 0x0FFF},
     },
    {
     {0x001A, 0x0000, 0x0000, 0x1000, 0x1000, 0x0000},
     },
    {
     {0x0001, 0x07FF, 0x0019, 0x0000, 0x0001, 0x0FFF},
     },
    {
     {0x001A, 0x0000, 0x0000, 0x1000, 0x1000, 0x0000},
     },
    {
     {0x0001, 0x07FF, 0x0019, 0x0000, 0x0001, 0x0FFF},
     },
    {
     {0x001A, 0x0000, 0x0000, 0x1000, 0x1000, 0x0000},
     },
    {
     {0x0001, 0x07FF, 0x0019, 0x0000, 0x0001, 0x0FFF},
     },
    {
     {0x001A, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
     },
    {
     {0x003C, 0x0000, 0x41CC, 0x8002, 0x41CC, 0x8002},
     },
    {
     {0x41CC, 0x8002, 0x426C, 0x8002, 0x003C, 0x0000},
     },
    {
     {0x41EC, 0x8002, 0x41EC, 0x8002, 0x41EC, 0x8002},
     },
    {
     {0x426C, 0x8002, 0x001E, 0x0000, 0x420C, 0x8002},
     },
    {
     {0x420C, 0x8002, 0x420C, 0x8002, 0x426C, 0x8002},
     },
    {
     {0x003C, 0x0000, 0x41AC, 0x8002, 0x41AC, 0x8002},
     },
    {
     {0x420C, 0x8002, 0x426C, 0x8002, 0x003C, 0x0000},
     },
    {
     {0x424C, 0x8002, 0x424C, 0x8002, 0x424C, 0x8002},
     },
    {
     {0x426C, 0x8002, 0x0000, 0x0000, 0x0000, 0x0000},
     },
    {
     {0xE2B4, 0x0000, 0x0177, 0xE890, 0x1770, 0x0177},
     },
    {
     {0x0000, 0xE890, 0x0177, 0x0000, 0x2BF2, 0x0000},
     },
    {
     {0x0000, 0xD40E, 0x0000, 0x0000, 0x2328, 0x0000},
     },
    {
     {0x1D4C, 0xDCD8, 0x0000, 0x1D4C, 0x1D4C, 0xE890},
     },
    {
     {0xF15A, 0xE2B4, 0xE890, 0xF15A, 0x0000, 0x0000},
     },
    {
     {0x0EA6, 0x0000, 0x0000, 0x0000, 0x03C0, 0xFC40},
     },
    {
     {0x0780, 0xF880, 0x0F00, 0xF100, 0x1680, 0xE980},
     },
};

static const CAMERA_RETURN_TRACK camera_return_tracks[6] = {
    {-1, 0,   0, 0, 0,    0,    {0, 0, 0, 0},         {0, 0, 0, 0}            },
    {0,  40,  0, 0, 0,    0,    {0, 0, 102, -102},    {-796, -796, -796, -796}},
    {0,  40,  0, 0, 0,    0,    {0, 0, 102, -102},    {796, 796, 796, 796}    },
    {1,  20,  5, 0, 5000, 5000, {0, 0, 102, -102},    {-227, -227, -227, -227}},
    {1,  40,  5, 0, 7000, 7000, {204, 204, 204, 204}, {-455, -455, -455, -455}},
    {0,  100, 0, 0, 0,    0,    {0, 0, 102, -102},    {796, 455, 568, 682}    },
};

#if USE_NET
const CAMERA_RETURN_TRACK *camera_return_by_index(uint32 index)
{
    return index < sizeof(camera_return_tracks) / sizeof(*camera_return_tracks) ? &camera_return_tracks[index] : NULL;
}
#endif

static const CAMERA_RETURN_TRACK *const camera_hit_tracks[CAMERA_HIT_CHOICE_COUNT][4] = {
    {&camera_return_tracks[1], &camera_return_tracks[1], &camera_return_tracks[1], &camera_return_tracks[5]},
    {&camera_return_tracks[2], &camera_return_tracks[2], &camera_return_tracks[2], &camera_return_tracks[5]},
    {&camera_return_tracks[3], &camera_return_tracks[3], &camera_return_tracks[3], &camera_return_tracks[5]},
    {&camera_return_tracks[0], &camera_return_tracks[0], &camera_return_tracks[3], &camera_return_tracks[5]},
    {&camera_return_tracks[4], &camera_return_tracks[4], &camera_return_tracks[4], &camera_return_tracks[5]},
};

static const CAMERA_HIT_GROUP camera_hit_grps[CAMERA_HIT_GROUP_COUNT] = {
    {0, 3},
    {4, 1},
    {3, 1},
};

static const CAMERA_HIT_RULE camera_hit_rules[CAMERA_HIT_RULE_COUNT] = {
    {0, 316, 300},
    {0, 715, 302},
    {9, 585, 301},
    {9, 586, 301},
};

static uint32 camera_choose_hit_track(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second);
static void camera_update_return_view(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 reset, uint32 distance);
static uint32 camera_prepare_return(void);
static uint32 camera_return_blend_duration(void);
static uint32 camera_return_interval(void);

static const sint16 orbit_pitch[8] = {960, -960, 1920, -1920, 3840, -3840, 5760, -5760};
static const sint16 orbit_yaw_vel[2] = {64, -64};

static uint32 camera_update_sel_action(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second, uint32 mode, uint32 distance, uint32 swap, uint32 incoming_result, uint32 incoming_heading)
{
    const ACTOR_IDENTITY *actor = swap ? second : first, *opponent = swap ? first : second;
    uint32 prev, category, offset, angle, val;
    ACTOR_ANIMATION_REFERENCE animation;
    sint32 kind;
    FUNCTION_MARKER(0x80066280, "SLUS_004.02");
    kind = camera_state.track_kind;
    if (kind < 0)
    {
        val = mode ? camera_state.track_key : 0;
        return camera_update_actor_action_track(val, actor, opponent, incoming_heading, incoming_result);
    }
    if (!kind)
    {
        camera_reset();
        return 0;
    }
    distance = ((sint32)(distance * 114) / 128);
    offset = camera_state.action_offset;
    angle = camera_state.action_angle;
    camera_fit_view(offset, angle, mode, distance, 1);
    if (mode)
        return 0;
    animation = actor_motion.playback[(uint32)(actor - actor_identity)].animation;
    prev = camera_state.track_animation_identity;
    if (actor_motion_animation_identity(&animation) == prev)
        return 0;
    if ((sint16)actor_motion.playback[(uint32)(actor - actor_identity)].mode <= 0)
        return 0;
    if (((uint8)animation_record_field(actor_motion_animation_view(&animation), flags)) == 37)
        return 0;
    camera_state.track_animation_identity = actor_motion_animation_identity(&animation);
    animation = actor_motion.playback[(uint32)(actor - actor_identity)].animation;
    kind = (sint16)camera_state.track_policy;
    category = ((uint8)animation_record_field(actor_motion_animation_view(&animation), flags));
    if (kind != 2 && !(sint16)actor_identity[(uint32)(actor - actor_identity)].motion_character && category == 99)
        camera_select_relative_action(((sint32)(sint16)(camera_state.action_dir)), actor, opponent);
    return 0;
}

static uint32 camera_should_return_from_action(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second)
{
    const ACTOR_ANIMATION_RECORD *first_animation, *second_animation;
    ACTOR_ANIMATION_REFERENCE first_src, second_src;
    ACTOR_FRAME_EVENT_INPUT first_event, second_event;
    size_t first_event_idx = 0, second_event_idx = 0;
    uint32 first_script, second_script, command;
    sint32 first_frame, second_frame, first_remaining = -1, second_remaining = -1;
    FUNCTION_MARKER(0x80067530, "SLUS_004.02");
    ACTOR_MOTION_PLAYBACK *motion_playback_second = &actor_motion.playback[(uint32)(second - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_first = &actor_motion.playback[(uint32)(first - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_first = &actor_motion.transition[(uint32)(first - actor_identity)];
    if ((sint16)motion_playback_first->mode <= 0)
        return 1;
    if ((sint16)motion_playback_second->mode >= 0)
        return 1;
    first_animation = actor_motion_animation_rec(&motion_playback_first->animation);
    first_src = motion_playback_first->animation;
    if ((uint8)animation_record_field(first_animation, flags) == 9)
        return 1;
    if ((sint16)camera_state.short_track == 1)
        return 0;
    second_animation = actor_motion_animation_rec(&motion_playback_second->animation);
    second_src = motion_playback_second->animation;
    first_script = animation_record_field(first_animation, frame_events);
    first_frame = (sint16)motion_playback_first->frame;
    second_frame = (sint16)motion_playback_second->frame;
    second_script = animation_record_field(second_animation, frame_events);
    if (animation_record_field(second_animation, action_flags) & 0x400000)
    {
        return 1;
    }
    first_event = first_script ? actor_frame_events(animation_resource_payload_input(&first_src, first_script), first_script) : (ACTOR_FRAME_EVENT_INPUT){0};
    if (first_event.events && actor_frame_event_field(first_event, first_event_idx, ACTOR_EVENT_FRAME))
    {
        do
        {
            command = actor_frame_event_field(first_event, first_event_idx, ACTOR_EVENT_COMMAND);
            if ((command & 0xFF00) == 0xB00)
                first_remaining = (sint32)actor_frame_event_field(first_event, first_event_idx, ACTOR_EVENT_FRAME) - first_frame;
            ++first_event_idx;
        } while (actor_frame_event_field(first_event, first_event_idx, ACTOR_EVENT_FRAME));
    }
    second_event = second_script ? actor_frame_events(animation_resource_payload_input(&second_src, second_script), second_script) : (ACTOR_FRAME_EVENT_INPUT){0};
    if (second_event.events && actor_frame_event_field(second_event, second_event_idx, ACTOR_EVENT_FRAME))
    {
        do
        {
            command = actor_frame_event_field(second_event, second_event_idx, ACTOR_EVENT_COMMAND);
            if ((command & 0xFF00) == 0xC00)
                second_remaining = (sint32)actor_frame_event_field(second_event, second_event_idx, ACTOR_EVENT_FRAME) - second_frame;
            ++second_event_idx;
        } while (actor_frame_event_field(second_event, second_event_idx, ACTOR_EVENT_FRAME));
    }
    if (first_remaining < 0 && second_remaining < 0)
        return 0;
    if (second_remaining < first_remaining)
    {
        if (first_remaining)
            return 0;
    }
    else if (second_remaining)
    {
        return 0;
    }
    return (sint16)transition_first->kind != 33;
}

void camera_update(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 *presentation_phase, uint32 incoming_result)
{
    uint32 mode, val, phase, sel, first, second, dir;
    ACTOR_ANIMATION_REFERENCE animation;
    uint32 duration, numerator, quotient, elapsed, reset, blend;
    sint32 owner, first_status, denominator, counter;
    uint32 cur_result = incoming_result;
    const ACTOR_IDENTITY *result_actor;
    const ACTOR_IDENTITY *finish_actor;
    FUNCTION_MARKER(0x800630D8, "SLUS_004.02");
    camera_render.active = 0;
    const ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    mode = match_control.session.mode;
    owner = -1;
    if ((sint16)actor_identity[0].motion_character == 4)
    {
        animation = actor_motion.playback[0].animation;
        if (((uint8)animation_record_field(actor_motion_animation_view(&animation), flags)) == 83)
            owner = 0;
    }
    if (owner != 0 && (sint16)actor_identity[1].motion_character == 4)
    {
        animation = actor_motion.playback[1].animation;
        if (((uint8)animation_record_field(actor_motion_animation_view(&animation), flags)) == 83)
            owner = 1;
    }
    val = match_control.demo_active;
    camera_state.special_actor = (uint16)((uint32)owner);
    if (val)
        mode = 6;
    if (mode > 8)
        return;
    if (mode == 6)
    {
        counter = (sint16)camera_state.manual_phase;
        if (!counter)
        {
            camera_reset();
            camera_init_view_cycle(&actor_identity[0], &actor_identity[1]);
            camera_init_views(&actor_identity[0], &actor_identity[1]);
            camera_clear_track_samples();
            camera_disable_approach_view();
            camera_state.manual_phase = (uint16)1;
        }
        else if (counter != 1)
        {
            camera_state.manual_phase = (uint16)0;
            return;
        }
        camera_update_view_cycle(&actor_identity[0], &actor_identity[1]);
        return;
    }
    if (mode == 8)
    {
        phase = *presentation_phase;
        if (!phase)
        {
            camera_reset();
            camera_init_view_cycle(&actor_identity[0], &actor_identity[1]);
            camera_init_views(&actor_identity[0], &actor_identity[1]);
            camera_clear_track_samples();
            camera_disable_approach_view();
            force_camera_init();
            *presentation_phase = 2;
        }
        else if (phase != 2)
        {
            return;
        }
        force_camera_update();
        return;
    }
    phase = *presentation_phase;
    switch (phase)
    {
        case 0:
            camera_reset();
            camera_init_view_cycle(&actor_identity[0], &actor_identity[1]);
            camera_init_views(&actor_identity[0], &actor_identity[1]);
            camera_clear_track_samples();
            camera_disable_approach_view();
            camera_init_intro(1, &actor_identity[0], &actor_identity[1]);
            camera_clear_track_key();
            camera_clear_track_state();
            *presentation_phase = 1;
            goto initial_blend;
        case 1:
        initial_blend:
            if ((sint16)camera_state.enabled)
            {
                camera_update_actor_samples(&actor_identity[0], &actor_identity[1], 0);
                camera_state.track_key = (0xFFFFFFFF);
                camera_clear_track_state();
                val = camera_blend_intro();
                blend = 4096 - val;
                camera_state.blend_weight[0] = (uint16)blend;
                camera_state.blend_weight[2] = (uint16)val;
                if ((sint32)(blend << 16) > 0)
                    camera_update_ordinary(&actor_identity[0], &actor_identity[1], (sint16)camera_state.prev_blend_weight[0] < 1, 5517);
                camera_blend_views();
                if ((sint16)camera_state.blend_weight[2] <= 0)
                {
                    camera_state.action_mode = (uint16)1;
                    *presentation_phase = 2;
                }
            }
            return;
        case 2:
            val = (sint16)camera_state.enabled;
            if (!val)
                return;
            camera_update_actor_samples(&actor_identity[0], &actor_identity[1], 0);
            owner = (sint16)camera_state.tracked_actor;
            if ((!owner && !(sint16)motion_playback_actor->mode) || (owner == 1 && !(sint16)motion_playback_opponent->mode))
                camera_state.tracked_actor = (uint16)0xFFFF;
            sel = camera_state.action_mode;
            switch ((sint16)(sel - 1))
            {
                case 0:
                    counter = (sint16)camera_state.action_enabled;
                    camera_state.track_key = (0xFFFFFFFF);
                    camera_state.blend_ticks = (uint16)0xFFFF;
                    camera_state.return_duration = (uint16)0xFFFF;
                    if (!counter)
                        break;
                    if ((sint16)camera_state.tracked_actor < 0)
                    {
                        first_status = (sint16)motion_playback_actor->mode;
                        if (first_status > 0 || (sint16)motion_playback_opponent->mode > 0)
                        {
                            sel = first_status < 1;
                            camera_state.action_owner = (uint16)sel;
                            camera_state.tracked_actor = (uint16)sel;
                            first = (camera_state.actor_sample[0].side_key);
                            second = (camera_state.actor_sample[1].side_key);
                            if (first == second)
                            {
                                first = (camera_state.actor_sample[2].side_key);
                                second = (camera_state.actor_sample[3].side_key);
                            }
                            dir = !((sint32)first < (sint32)second);
                            if (sel)
                                dir = 1 - dir;
                            cur_result = 0x800B0000;
                            owner = (sint16)camera_state.action_owner;
                            camera_state.action_dir = (uint16)dir;
                            camera_state.return_duration = (uint16)0xFFFF;
                            duration = camera_select_actor_track(&actor_identity[0], &actor_identity[1], owner, dir);
                            if ((sint32)duration < 0)
                            {
                                camera_state.track_key = (0xFFFFFFFF);
                            }
                            else
                            {
                                if (camera_state.track_kind >= 0)
                                {
                                    camera_prepare_action(actor, opponent);
                                    camera_state.action_phase = (uint16)16;
                                    sel = 3;
                                }
                                else
                                {
                                    sel = 6;
                                    camera_state.action_phase = (uint16)0xFFFF;
                                }
                                camera_state.action_mode = (uint16)sel;
                                camera_state.blend_duration = (uint16)duration;
                                camera_state.blend_ticks = (uint16)duration;
                            }
                            break;
                        }
                    }
                    sel = camera_choose_hit_track(&actor_identity[0], &actor_identity[1]);
                    if ((sint32)sel < 0)
                        break;
                    first = (camera_state.actor_sample[0].side_key);
                    second = (camera_state.actor_sample[1].side_key);
                    camera_state.action_owner = (uint16)sel;
                    if (first == second)
                    {
                        first = (camera_state.actor_sample[2].side_key);
                        second = (camera_state.actor_sample[3].side_key);
                    }
                    dir = !((sint32)first < (sint32)second);
                    if (sel)
                        dir = 1 - dir;
                    camera_state.action_dir = (uint16)dir;
                    duration = camera_prepare_return();
                    if ((sint32)duration >= 0 && camera_state.track_kind >= 0)
                    {
                        camera_state.action_mode = (uint16)8;
                        camera_state.blend_duration = (uint16)duration;
                        camera_state.blend_ticks = (uint16)duration;
                        val = camera_return_interval();
                        camera_state.return_duration = (uint16)val;
                        camera_state.return_ticks = (uint16)val;
                    }
                    goto save_duration;
                case 1:
                    owner = (sint16)camera_state.action_owner;
                    camera_state.blend_weight[1] = (uint16)4096;
                    camera_state.blend_weight[2] = (uint16)0;
                    camera_state.blend_weight[0] = (uint16)0;
                    if (!owner && camera_should_return_from_action(&actor_identity[0], &actor_identity[1]))
                        goto start_return_blend;
                    if ((sint16)camera_state.action_owner != 1 || !camera_should_return_from_action(&actor_identity[1], &actor_identity[0]))
                        break;
                start_return_blend:
                    duration = camera_choose_return_duration();
                    camera_state.action_mode = (uint16)4;
                save_duration:
                    camera_state.blend_duration = (uint16)duration;
                    camera_state.blend_ticks = (uint16)duration;
                    break;
                case 2:
                    counter = (sint16)camera_state.action_phase;
                    val = camera_state.action_phase;
                    if (counter >= 0)
                    {
                        camera_state.action_phase = (uint16)(val - 1);
                        animation = motion_playback_actor->animation;
                        if (((uint8)animation_record_field(actor_motion_animation_view(&animation), flags)) != 9)
                        {
                            animation = motion_playback_opponent->animation;
                            if (((uint8)animation_record_field(actor_motion_animation_view(&animation), flags)) != 9)
                                break;
                        }
                        camera_state.track_key = (0xFFFFFFFF);
                        camera_state.action_phase = (uint16)0xFFFF;
                        camera_state.action_mode = (uint16)1;
                        break;
                    }
                    numerator = (sint16)camera_state.blend_ticks;
                    denominator = (sint16)camera_state.blend_duration;
                    numerator <<= 12;
                    quotient = denominator ? (uint32)((sint32)numerator / denominator) : ((sint32)numerator < 0 ? 1 : 0xFFFFFFFF);
                    owner = (sint16)camera_state.action_owner;
                    camera_state.blend_weight[0] = (uint16)quotient;
                    camera_state.blend_weight[1] = (uint16)(4096 - quotient);
                    if (!owner && camera_should_return_from_action(&actor_identity[0], &actor_identity[1]))
                        goto interrupt_blend;
                    if ((sint16)camera_state.action_owner == 1 && camera_should_return_from_action(&actor_identity[1], &actor_identity[0]))
                    {
                    interrupt_blend:
                        duration = camera_choose_return_duration();
                        counter = (sint16)camera_state.blend_weight[1];
                        camera_state.blend_duration = (uint16)duration;
                        camera_state.blend_ticks = (uint16)duration;
                        if (!counter)
                        {
                            camera_state.action_mode = (uint16)1;
                        }
                        else if (!(sint16)camera_state.blend_weight[0])
                        {
                            camera_state.action_mode = (uint16)4;
                        }
                        else
                        {
                            camera_state.blend_weight[4] = (uint16)4096;
                            camera_state.blend_weight[1] = (uint16)0;
                            camera_state.blend_weight[0] = (uint16)0;
                            camera_state.action_mode = (uint16)5;
                            camera_snapshot_view(3);
                        }
                    }
                    else
                    {
                        val = camera_state.blend_ticks - 1;
                        camera_state.blend_ticks = (uint16)val;
                        if ((sint32)(val << 16) < 0)
                            camera_state.action_mode = (uint16)2;
                    }
                    break;
                case 3:
                case 4:
                    numerator = (sint16)camera_state.blend_ticks;
                    denominator = (sint16)camera_state.blend_duration;
                    numerator <<= 12;
                    quotient = denominator ? (uint32)((sint32)numerator / denominator) : ((sint32)numerator < 0 ? 1 : 0xFFFFFFFF);
                    elapsed = camera_state.blend_ticks - 1;
                    camera_state.blend_ticks = (uint16)elapsed;
                    if ((sint16)(sel - 1) == 3)
                    {
                        camera_state.blend_weight[0] = (uint16)(4096 - quotient);
                        camera_state.blend_weight[1] = (uint16)quotient;
                        if ((sint32)(elapsed << 16) < 0)
                        {
                            camera_state.blend_duration = (uint16)0xFFFF;
                            camera_state.blend_ticks = (uint16)0xFFFF;
                            camera_state.action_mode = (uint16)1;
                        }
                    }
                    else
                    {
                        camera_state.blend_weight[4] = (uint16)quotient;
                        camera_state.blend_weight[0] = (uint16)(4096 - quotient);
                        if ((sint32)(elapsed << 16) < 0)
                            camera_state.action_mode = (uint16)1;
                    }
                    break;
                case 5:
                    reset = 0;
                    if ((sint16)camera_state.track_reset)
                    {
                        camera_state.action_phase = (uint16)0xFFFD;
                        camera_state.track_reset = (uint16)0;
                    }
                    else if ((sint16)camera_state.action_phase == -1)
                    {
                        reset = 1;
                        camera_state.action_phase = (uint16)0xFFFE;
                    }
                    owner = (sint16)camera_state.action_owner;
                    duration = camera_update_sel_action(actor, opponent, reset, 5517, owner, cur_result, owner ? 0x800AAAB4 : 0x800A9228);
                    if ((sint32)duration < 0)
                        return;
                    cur_result = 4096;
                    numerator = duration << 12;
                    camera_state.blend_weight[1] = (uint16)0;
                    quotient = ((sint32)numerator / 320);
                    camera_state.blend_weight[0] = (uint16)quotient;
                    camera_state.blend_weight[2] = (uint16)(4096 - quotient);
                    animation = motion_playback_actor->animation;
                    if (((uint8)animation_record_field(actor_motion_animation_view(&animation), flags)) != 9)
                    {
                        animation = motion_playback_opponent->animation;
                        if (((uint8)animation_record_field(actor_motion_animation_view(&animation), flags)) != 9)
                            goto check_owner_end;
                    }
                    camera_choose_return_duration();
                    camera_state.blend_duration = (uint16)8;
                    camera_state.blend_ticks = (uint16)8;
                    if (duration == 320)
                    {
                        camera_state.action_mode = (uint16)1;
                    }
                    else
                    {
                        camera_state.blend_weight[4] = (uint16)4096;
                        camera_state.blend_weight[2] = (uint16)0;
                        camera_state.blend_weight[0] = (uint16)0;
                        camera_state.action_mode = (uint16)5;
                        camera_snapshot_view(3);
                    }
                    goto clear_camera_phase;
                check_owner_end:
                    owner = (sint16)camera_state.action_owner;
                    if ((!owner && (sint16)motion_playback_actor->mode < 0) || (owner == 1 && (sint16)motion_playback_opponent->mode < 0))
                    {
                        camera_state.blend_duration = (uint16)35;
                        camera_state.blend_ticks = (uint16)35;
                        camera_state.blend_weight[4] = (uint16)4096;
                        camera_state.blend_weight[2] = (uint16)0;
                        camera_state.blend_weight[0] = (uint16)0;
                        camera_state.action_mode = (uint16)5;
                        camera_snapshot_view(3);
                    clear_camera_phase:
                        camera_state.action_phase = (uint16)0xFFFF;
                        camera_state.track_key = (0xFFFFFFFF);
                    }
                    else
                    {
                        counter = (sint16)camera_state.action_phase;
                        cur_result = 0x800B0000;
                        if (counter == -2 && !duration)
                        {
                            camera_state.action_phase = (uint16)0xFFFD;
                        }
                        else if ((sint16)camera_state.action_phase == -3 && duration == 320)
                        {
                            duration = camera_choose_return_duration();
                            camera_state.blend_duration = (uint16)duration;
                            camera_state.blend_ticks = (uint16)duration;
                            camera_state.action_mode = (uint16)1;
                            camera_state.action_phase = (uint16)0xFFFF;
                            camera_clear_track_samples();
                        }
                    }
                    break;
                case 7:
                    elapsed = camera_state.return_ticks;
                    camera_state.blend_weight[1] = (uint16)4096;
                    camera_state.blend_weight[2] = (uint16)0;
                    camera_state.blend_weight[0] = (uint16)0;
                    elapsed -= 1;
                    camera_state.return_ticks = (uint16)elapsed;
                    if ((sint32)(elapsed << 16) <= 0)
                    {
                        camera_return_blend_duration();
                        camera_state.return_duration = (uint16)0xFFFF;
                        camera_state.action_mode = (uint16)1;
                        camera_state.blend_weight[0] = (uint16)4096;
                        camera_state.blend_weight[2] = (uint16)0;
                        camera_state.blend_weight[1] = (uint16)0;
                        camera_state.blend_duration = (uint16)0xFFFF;
                        camera_state.blend_ticks = (uint16)0xFFFF;
                    }
                    break;
                default:
                    camera_reset();
                    break;
            }
            if ((sint16)camera_state.blend_weight[1] > 0)
            {
                reset = (sint16)camera_state.prev_blend_weight[1] < 1;
                counter = (sint16)camera_state.return_duration;
                owner = (sint16)camera_state.action_owner;
                if (counter < 0)
                    camera_update_sel_action(actor, opponent, reset, 5517, owner, cur_result, owner ? 0x800AAAB4 : 0x800A9228);
                else
                    camera_update_return_view(&actor_identity[0], &actor_identity[1], reset, 5517);
            }
            if ((sint16)camera_state.blend_weight[0] > 0)
                camera_update_ordinary(&actor_identity[0], &actor_identity[1], (sint16)camera_state.prev_blend_weight[0] < 1, 5517);
            camera_blend_views();
            return;
        case 3:
        case 4:
            camera_stop_shake();
            result_actor = *presentation_phase == 3 ? &actor_identity[0] : &actor_identity[1];
            camera_begin_result_view(result_actor);
            *presentation_phase = 5;
            camera_update_result_view();
            return;
        case 5:
            camera_update_result_view();
            return;
        case 6:
        case 7:
            camera_stop_shake();
            finish_actor = *presentation_phase == 6 ? &actor_identity[0] : &actor_identity[1];
            val = actor_health[(uint32)(finish_actor - actor_identity)].cur;
            camera_update_finish_view(finish_actor, val == 0);
            return;
        case 8:
            return;
        default:
            return;
    }
}

static uint32 camera_blend_intro(void)
{
    CAMERA_VIEW camera;
    const CAMERA_INTRO_OFFSET *offset;
    uint32 numerator, denominator, quotient, angle, factor, product, x, y, z, target_x, target_y, val;
    sint32 counter;
    FUNCTION_MARKER(0x800684B4, "SLUS_004.02");
    offset = &camera_intro_offsets[camera_state.intro_pattern + CAMERA_INTRO_ORIGIN];
    if (match_control.session.mode == 7)
        offset = &camera_intro_offsets[CAMERA_INTRO_ORIGIN + 10];
    camera_copy_view(&camera, 0);
    numerator = (uint32)(sint16)camera_state.intro_ticks << 10;
    denominator = camera_state.intro_duration;
    if (!denominator)
        quotient = (sint32)numerator < 0 ? 1 : 0xFFFFFFFF;
    else
        quotient = ((sint64)(sint32)numerator / (sint64)(sint32)denominator);
    angle = (quotient + 3072) & 0xFFF;
    factor = (rsin(angle) + 4096);
    product = (uint32)(offset == &camera_intro_offsets[CAMERA_INTRO_ORIGIN - 4] ? (sint16)camera_hit_weights.cumulative[4] : offset->x) * factor;
    target_x = camera_state.intro_base.word[0];
    x = target_x + (uint32)((sint32)product / 4096);
    product = (uint32)(offset == &camera_intro_offsets[CAMERA_INTRO_ORIGIN - 1] ? (sint16)camera_hit_weights.ready : offset->y) * factor;
    target_y = camera_state.intro_base.word[1];
    y = target_y + (uint32)((sint32)product / 4096);
    product = (uint32)(offset == &camera_intro_offsets[CAMERA_INTRO_ORIGIN - 8] ? (sint16)camera_hit_weights.cumulative[3] : offset == &camera_intro_offsets[CAMERA_INTRO_ORIGIN - 1] ? (sint16)(camera_hit_weights.ready >> 16) : offset->z) * factor;
    z = camera_state.intro_base.word[2] + (uint32)((sint32)product / 4096);
    camera_build_view(&camera, x, y, z, target_x, target_y, 0, camera.word[5]);
    camera_write_view(camera.word[0], camera.word[1], camera.word[2], camera.word[3], camera.word[4], camera.word[5], 2);
    val = camera_state.intro_ticks - 1;
    camera_state.intro_ticks = ((uint16)val);
    counter = (sint16)val;
    return counter >= 17 ? 4096 : (uint32)counter << 8;
}

static uint32 camera_blend_views(void)
{
    CAMERA_VIEW view0, view1;
    uint32 row, mask = 0, other;
    sint32 weight, angle;
    FUNCTION_MARKER(0x80062B74, "SLUS_004.02");
    for (row = 0; row < 5; ++row)
    {
        if ((sint16)camera_state.blend_weight[row] > 0)
            mask |= 1 << row;
    }
    if (mask == 1)
        camera_apply_view(0);
    else if (mask == 2)
        camera_apply_view(1);
    else if (mask == 4)
        camera_apply_view(2);
    else if (mask == 16)
        camera_apply_view(4);
    else if (mask == 3 || mask == 5 || mask == 17)
    {
        other = mask == 3 ? 1 : (mask == 5 ? 2 : 4);
        camera_copy_view(&view0, 0);
        camera_copy_view(&view1, other);
        if (mask == 17)
        {
            angle = (sint16)camera_state.blend_weight[0];
            angle = (angle / 2 - 1024) & 0xFFF;
            weight = (sint16)(uint16)rsin((uint32)angle);
            weight = weight / 2 + 2048;
        }
        else
        {
            weight = (sint16)camera_state.blend_weight[0];
        }
        camera_blend_pair(view0.word[0], view0.word[1], view0.word[2], view0.word[3], view0.word[4], view0.word[5], view1.word[0], view1.word[1], view1.word[2], view1.word[3], view1.word[4], view1.word[5], weight);
    }
    else
    {
        camera_reset();
    }
    for (row = 0; row < 5; ++row)
    {
        other = camera_state.blend_weight[row];
        camera_state.prev_blend_weight[row] = ((uint16)other);
    }
    return 0;
}

static void camera_clear_track_state(void)
{
    FUNCTION_MARKER(0x800666CC, "SLUS_004.02");
    camera_state.track_sample = (uint16)0xFFFF;
    camera_state.track_samples = (POSE_CHANNEL_INPUT){0};
}

static void camera_select_action(uint32 dir, const ACTOR_IDENTITY *actor)
{
    uint32 prev, result;
    FUNCTION_MARKER(0x80062E44, "SLUS_004.02");
    prev = camera_state.action_owner;
    camera_state.action_dir = (uint16)dir;
    camera_state.return_duration = (uint16)0xFFFF;
    camera_state.tracked_actor = (uint16)prev;
    result = camera_reselect_actor_track(actor, dir);
    if ((sint32)result < 0)
    {
        camera_state.track_key = (0xFFFFFFFF);
    }
    else if (camera_state.track_kind < 0)
    {
        camera_state.action_phase = (uint16)0xFFFF;
        camera_state.action_mode = (uint16)6;
        camera_state.blend_duration = (uint16)result;
        camera_state.blend_ticks = (uint16)result;
    }
    else
    {
        camera_state.action_phase = (uint16)16;
        camera_state.action_mode = (uint16)2;
        camera_state.blend_duration = (uint16)1;
        camera_state.blend_ticks = (uint16)1;
        camera_clear_track_samples();
    }
    camera_state.action_phase = (uint16)0xFFFF;
    camera_state.blend_weight[1] = (uint16)4096;
    camera_state.blend_weight[0] = (uint16)0;
    camera_state.blend_weight[2] = (uint16)0;
    camera_state.short_track = (uint16)1;
}

static void camera_select_relative_action(uint32 dir, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 prev, result, val, data;
    sint32 angle;
    FUNCTION_MARKER(0x80062F24, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_opponent = &actor_transform[(uint32)(opponent - actor_identity)];
    prev = camera_state.action_owner;
    camera_state.action_dir = (uint16)dir;
    camera_state.return_duration = (uint16)0xFFFF;
    camera_state.tracked_actor = (uint16)prev;
    result = camera_reselect_actor_track(actor, dir);
    if ((sint32)result < 0)
    {
        camera_state.track_key = (0xFFFFFFFF);
    }
    else if (camera_state.track_kind < 0)
    {
        angle = (sint16)transform_opponent->facing[0].heading;
        camera_state.action_angle = ((1024 - angle / 16) & 0xFFF);
        val = actor_pose_root[(uint32)(opponent - actor_identity)].word[5];
        data = camera_state.track_key;
        camera_state.anchor.x = (val);
        camera_state.anchor.y = (transform_opponent->pos[1]);
        val = actor_pose_root[(uint32)(opponent - actor_identity)].word[7];
        camera_state.track_sample = (uint16)0;
        camera_state.anchor.z = (val);
        camera_start_track(data);
        camera_state.track_reset = (uint16)1;
        camera_state.action_phase = (uint16)0xFFFF;
        camera_state.action_mode = (uint16)6;
        camera_state.blend_duration = (uint16)result;
        camera_state.blend_ticks = (uint16)result;
    }
    else
    {
        camera_state.action_phase = (uint16)16;
        camera_state.action_mode = (uint16)2;
        camera_state.blend_duration = (uint16)1;
        camera_state.blend_ticks = (uint16)1;
        camera_clear_track_samples();
    }
    camera_state.action_phase = (uint16)0xFFFF;
    camera_state.blend_weight[1] = (uint16)4096;
    camera_state.blend_weight[0] = (uint16)0;
    camera_state.blend_weight[2] = (uint16)0;
    camera_state.short_track = (uint16)1;
}

static void camera_prepare_action(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    const ACTOR_RENDER_ACTOR *render_actor = &actor_render_state.actor[(uint32)(actor - actor_identity)];
    const ACTOR_RENDER_ACTOR *render_opponent = &actor_render_state.actor[(uint32)(opponent - actor_identity)];
    uint32 x1;
    uint32 x0;
    uint32 z1;
    uint32 z0;
    sint32 height0;
    sint32 height1;
    uint32 angle;
    uint32 distance;
    uint32 adjust;
    uint32 idx;
    FUNCTION_MARKER(0x800661B8, "SLUS_004.02");
    x1 = (camera_state.actor_sample[1].pos.x);
    x0 = (camera_state.actor_sample[0].pos.x);
    height0 = (sint16)render_actor->scr.x;
    z1 = (camera_state.actor_sample[1].pos.z);
    z0 = (camera_state.actor_sample[0].pos.z);
    height1 = (sint16)render_opponent->scr.x;
    angle = (sint32)(sint16)geometry_dir_angle12(x1 - x0, z1 - z0);
    if (height0 >= height1)
        angle = (angle + 2048) & 0xFFF;
    angle <<= 6;
    idx = (uint32)camera_state.track_kind - 1;
    camera_choose_action_offsets(idx, &distance, &adjust);
    if ((sint16)camera_state.action_dir)
        angle -= adjust;
    else
        angle += adjust;
    camera_state.action_angle = (angle);
    camera_state.action_offset = (distance);
}

uint32 camera_reset_manual(void)
{
    FUNCTION_MARKER(0x80063070, "SLUS_004.02");
    camera_state.manual_phase = (uint16)0;
    return 0x800B0000;
}

uint32 camera_reset(void)
{
    uint32 idx;
    uint32 mode;
    FUNCTION_MARKER(0x80062A10, "SLUS_004.02");
    memset(&camera_render, 0, sizeof(camera_render));
    hd_reseed_snapshots();
    camera_state.transform.data.pitch = (0);
    camera_state.transform.data.yaw = (0);
    camera_state.transform.data.roll = (0);
    camera_state.transform.data.pos.x = (0);
    camera_state.transform.data.pos.y = (sint32)0xFFFFFB50;
    camera_state.transform.data.pos.z = (0);
    for (idx = 0; idx < 5; ++idx)
    {
        camera_state.prev_blend_weight[idx] = (uint16)0;
        camera_state.blend_weight[idx] = (uint16)0;
    }
    camera_state.blend_weight[0] = (uint16)4096;
    camera_state.action_mode = (uint16)1;
    camera_state.action_phase = (uint16)0xFFFF;
    camera_state.tracked_actor = (uint16)0xFFFF;
    camera_state.blend_duration = (uint16)0xFFFF;
    camera_state.blend_ticks = (uint16)0xFFFF;
    camera_state.return_duration = (uint16)0xFFFF;
    camera_state.return_ticks = (uint16)0xFFFF;
    camera_state.special_actor = (uint16)0xFFFF;
    camera_state.track_reset = (uint16)0;
    camera_state.enabled = (uint16)1;
    camera_state.intro_ticks = (uint16)0;
    camera_bind_actor_anchors();
    mode = match_control.session.mode;
    camera_state.action_enabled = (uint16)(mode < 6 || mode >= 9);
    return mode < 9;
}

static void camera_init_proj(void)
{
    FUNCTION_MARKER(0x80063CBC, "SLUS_004.02");
    camera_state.focal_distance = (sint16)500;
    camera_state.min_focal_distance = (sint16)500;
    camera_state.max_focal_distance = (sint16)500;
    camera_state.use_fixed_distance = (uint16)1;
    camera_state.track_policy = (uint16)0;
    SetGeomScreen(500);
}

static void camera_set_proj_distance(sint32 distance)
{
    sint32 minimum;
    FUNCTION_MARKER(0x80063C64, "SLUS_004.02");
    minimum = camera_state.min_focal_distance;
    if (distance < minimum)
        distance = minimum;
    else
    {
        sint32 maximum = camera_state.max_focal_distance;
        if (maximum < distance)
            distance = maximum;
    }
    SetGeomScreen(distance);
}

static uint32 camera_update_track(uint32 data, CAMERA_TRACK_FRAME *output, uint32 flags)
{
    uint16 samples[7];
    POSE_CHANNEL_INPUT track;
    uint32 len;
    uint32 sample;
    uint32 idx;
    sint32 depth;
    sint32 val;

    FUNCTION_MARKER(0x800663F8, "SLUS_004.02");
    if (data)
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        uint32 physical = data & 0x1FFFFFFFu;
        uint32 seg = data >> 29;
        uint32 pos = data & (PSX_DRAM_SIZE - 1u);
        const uint8 *bytes;
        uint32 size;

        XASSERT(physical < PSX_DRAM_SIZE || ((seg == 4 || seg == 5) && physical < 0x00800000u));
        if (pos < sizeof(work_unallocated_carry))
        {
            bytes = work_unallocated_carry.bytes + pos;
            size = (uint32)sizeof(work_unallocated_carry) - pos;
        }
        else
        {
            XASSERT(storage.data != NULL && pos >= 0xB0548u);
            bytes = storage.data + (pos - 0xB0548u);
            size = PSX_DRAM_SIZE - pos;
        }
        XASSERT(size >= 2 * sizeof(POSE_COMPRESSED_WORD));
        camera_state.track_samples = pose_stream_channel((RESOURCE_ARCHIVE_SECTION){bytes + 2, data + 2, size - 2}, 0);
        camera_state.track_sample = (uint16)0;
        len = actor_pose_track_len(camera_state.track_samples);
        camera_state.track_len = (uint16)len;
        if (flags)
            return ((sint32)(sint16)len + 1);
        return (uint32)bytes[0] | ((uint32)bytes[1] << 8);
    }
    sample = camera_state.track_sample;
    track = camera_state.track_samples;
    camera_state.track_sample = (uint16)(sample + 1);
    if (sample >= camera_state.track_len)
    {
        output->distance = (uint16)(flags ? 450 : 550);
        output->depth = (uint16)(flags ? 0 : 320);
        return 0;
    }
    if (!track.words)
        track = pose_stream_channel((RESOURCE_ARCHIVE_SECTION){work_unallocated_carry.bytes, 0, sizeof(work_unallocated_carry)}, 0);
    actor_pose_decode_track(track, samples, ((sint32)(sint16)sample));
    if (flags)
    {
        for (idx = 0; idx < 6; ++idx)
            output->coords[idx] = (uint16)((sint32)(sint16)samples[idx] / 2);
        output->distance = (uint16)450;
        output->depth = (uint16)0;
    }
    else
    {
        depth = (sint32)(sint16)samples[6] / 8;
        if (depth < 0)
            depth = 0;
        else if (depth >= 321 || (sint16)camera_state.track_sample >= (sint16)camera_state.track_len)
            depth = 320;
        for (idx = 0; idx < 6; ++idx)
        {
            val = (sint32)(sint16)samples[idx] * 20;
            output->coords[idx] = (uint16)(val / 32);
        }
        output->distance = (uint16)550;
        output->depth = (uint16)depth;
    }
    return 0;
}

static uint32 camera_start_track(uint32 data)
{
    FUNCTION_MARKER(0x80066DC4, "SLUS_004.02");
    camera_update_track(data, data ? NULL : (CAMERA_TRACK_FRAME *)work_unallocated_carry.bytes, 0);
    return camera_update_track(0, &camera_state.track_frame, 0);
}

static void camera_clear_track_key(void)
{
    FUNCTION_MARKER(0x80066138, "SLUS_004.02");
    camera_state.track_key = (0xFFFFFFFF);
}

uint32 camera_update_sequence(uint32 mode, uint32 category, uint32 side)
{
    uint32 sel, data, result;
    FUNCTION_MARKER(0x800670FC, "SLUS_004.02");
    if (mode)
    {
        --mode;
        if (mode >= 2)
            return 1;
        camera_state.sequence_next = (uint8)0;
        camera_state.sequence_mode = (uint8)mode;
        if (!mode)
        {
            side = 0;
            category = 43;
        }
        else
        {
            category = 75;
            if ((sint16)actor_identity[0].motion_character == 14)
                side = 0;
            else if ((sint16)actor_identity[1].motion_character == 14)
                side = 1;
        }
        data = camera_choose_track(category, 0, side, &sel);
        camera_state.track_kind = (sint16)0xFFFF;
        camera_state.blend_weight[2] = (uint16)4096;
        camera_state.track_sample = (uint16)0;
        camera_state.enabled = (uint16)0;
        camera_state.anchor.x = (0);
        camera_state.anchor.y = (0);
        camera_state.anchor.z = (0);
        camera_state.action_angle = (0);
        camera_state.mirror_track = (uint16)0;
        camera_state.blend_weight[0] = (uint16)0;
        camera_state.blend_weight[1] = (uint16)0;
        camera_state.use_fixed_distance = (uint16)1;
        result = camera_update_track(data, data ? NULL : (CAMERA_TRACK_FRAME *)work_unallocated_carry.bytes, 1);
        camera_state.sequence_ticks = (uint16)(result - 1);
        camera_update_track(0, &camera_state.track_frame, 1);
        camera_disable_approach_view();
    }
    if (camera_state.track_kind >= 0)
        return 1;
    camera_state.action_angle = (0);
    result = camera_update_scripted_track();
    camera_apply_view(2);
    return result;
}

static uint32 camera_update_action_track(void)
{
    CAMERA_VIEW camera;
    uint32 eye_x;
    uint32 eye_y;
    uint32 eye_z;
    uint32 target_x;
    uint32 target_y;
    uint32 target_z;
    uint32 distance;
    uint32 scale;
    uint32 angle;
    uint32 s;
    uint32 c;
    uint32 depth;
    uint32 center_x;
    uint32 center_y;
    uint32 center_z;
    uint32 world_x;
    uint32 world_y;
    uint32 world_z;
    uint32 world_target_x;
    uint32 world_target_y;
    uint32 world_target_z;

    FUNCTION_MARKER(0x800666F0, "SLUS_004.02");
    eye_x = (sint16)camera_state.track_frame.eye[0];
    distance = (sint16)camera_state.track_frame.distance;
    target_x = (sint16)camera_state.track_frame.target[0];
    eye_y = (sint16)camera_state.track_frame.eye[1];
    target_y = (sint16)camera_state.track_frame.target[1];
    eye_z = (sint16)camera_state.track_frame.eye[2];
    target_z = (sint16)camera_state.track_frame.target[2];
    depth = (sint16)camera_state.track_frame.depth;
    if ((sint16)camera_state.mirror_track)
    {
        eye_z = (sint32)(sint16)(0 - eye_z);
        target_z = (sint32)(sint16)(0 - target_z);
    }
    angle = (camera_state.action_angle & 0xFFF) * 2;
    s = rsin((angle) >> 1);
    c = rcos((angle) >> 1);
    if ((sint16)camera_state.use_fixed_distance)
    {
        scale = camera_state.focal_distance;
        eye_x = (sint32)(sint16)(target_x + camera_divide((eye_x - target_x) * scale, distance));
        eye_y = (sint32)(sint16)(target_y + camera_divide((eye_y - target_y) * scale, distance));
        eye_z = (sint32)(sint16)(target_z + camera_divide((eye_z - target_z) * scale, distance));
        distance = scale;
    }
    center_x = (camera_state.anchor.x);
    world_x = center_x + camera_divide(c * eye_x - s * eye_z, 4096);
    center_z = (camera_state.anchor.z);
    world_z = center_z + camera_divide(s * eye_x + c * eye_z, 4096);
    world_target_x = center_x + camera_divide(c * target_x - s * target_z, 4096);
    world_target_z = center_z + camera_divide(s * target_x + c * target_z, 4096);
    center_y = (camera_state.anchor.y);
    world_y = center_y + eye_y;
    world_target_y = center_y + target_y;
    camera_build_view(&camera, world_x, world_y, world_z, world_target_x, world_target_y, world_target_z, distance);
    camera_write_view(camera.word[0], camera.word[1], camera.word[2], camera.word[3], camera.word[4], camera.word[5], 2);
    camera_update_track(0, &camera_state.track_frame, 0);
    return depth;
}

static uint32 camera_update_scripted_track(void)
{
    CAMERA_VIEW camera;
    uint32 eye_x;
    uint32 eye_y;
    uint32 eye_z;
    uint32 target_x;
    uint32 target_y;
    uint32 target_z;
    uint32 distance;
    uint32 scale;
    uint32 angle;
    uint32 s;
    uint32 c;
    uint32 depth;
    uint32 remaining;
    uint32 next;
    uint32 data;
    uint32 center_x;
    uint32 center_y;
    uint32 center_z;
    uint32 world_x;
    uint32 world_y;
    uint32 world_z;
    uint32 world_target_x;
    uint32 world_target_y;
    uint32 world_target_z;

    FUNCTION_MARKER(0x80066A18, "SLUS_004.02");
    eye_x = (sint16)camera_state.track_frame.eye[0];
    distance = (sint16)camera_state.track_frame.distance;
    target_x = (sint16)camera_state.track_frame.target[0];
    eye_y = (sint16)camera_state.track_frame.eye[1];
    target_y = (sint16)camera_state.track_frame.target[1];
    eye_z = (sint16)camera_state.track_frame.eye[2];
    target_z = (sint16)camera_state.track_frame.target[2];
    depth = (sint16)camera_state.track_frame.depth;
    if ((sint16)camera_state.mirror_track)
    {
        eye_z = (sint32)(sint16)(0 - eye_z);
        target_z = (sint32)(sint16)(0 - target_z);
    }
    angle = (camera_state.action_angle & 0xFFF) * 2;
    s = rsin((angle) >> 1);
    c = rcos((angle) >> 1);
    if ((sint16)camera_state.use_fixed_distance)
    {
        scale = camera_state.focal_distance;
        eye_x = (sint32)(sint16)(target_x + camera_divide((eye_x - target_x) * scale, distance));
        eye_y = (sint32)(sint16)(target_y + camera_divide((eye_y - target_y) * scale, distance));
        eye_z = (sint32)(sint16)(target_z + camera_divide((eye_z - target_z) * scale, distance));
        distance = scale;
    }
    center_x = (camera_state.anchor.x);
    world_x = center_x + camera_divide(c * eye_x - s * eye_z, 4096);
    center_z = (camera_state.anchor.z);
    world_z = center_z + camera_divide(s * eye_x + c * eye_z, 4096);
    world_target_x = center_x + camera_divide(c * target_x - s * target_z, 4096);
    world_target_z = center_z + camera_divide(s * target_x + c * target_z, 4096);
    center_y = (camera_state.anchor.y);
    world_y = center_y + eye_y;
    world_target_y = center_y + target_y;
    camera_build_view(&camera, world_x, world_y, world_z, world_target_x, world_target_y, world_target_z, distance);
    camera_write_view(camera.word[0], camera.word[1], camera.word[2], camera.word[3], camera.word[4], camera.word[5], 2);
    camera_update_track(0, &camera_state.track_frame, 1);
    remaining = camera_state.sequence_ticks - 1;
    camera_state.sequence_ticks = (uint16)remaining;
    if ((sint16)remaining > 0)
        return depth;
    if (camera_state.sequence_mode == 1)
        return 1;
    next = camera_state.sequence_next;
    camera_state.track_sample = (uint16)0;
    next = (next + 1) & 255;
    camera_state.sequence_next = (uint8)next;
    data = camera_choose_sequence_track(0, next, 0, 0);
    remaining = camera_update_track(data, data ? NULL : (CAMERA_TRACK_FRAME *)work_unallocated_carry.bytes, 1);
    camera_state.sequence_ticks = (uint16)(remaining - 1);
    camera_update_track(0, &camera_state.track_frame, 1);
    return depth;
}

static void camera_update_return_view(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 reset, uint32 distance)
{
    CAMERA_VIEW camera;
    const CAMERA_RETURN_TRACK *rec;
    sint32 kind;
    uint32 heading;
    uint32 random;
    uint32 pitch;
    uint32 yaw;
    uint32 offset;
    uint32 factor;
    uint32 start;
    uint32 end;
    uint32 radius;
    uint32 pitch_idx;
    uint32 yaw_idx;
    uint32 s_pitch;
    uint32 c_pitch;
    uint32 s_yaw;
    uint32 c_yaw;
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 focal;
    uint32 target_x;
    uint32 target_y;
    uint32 target_z;

    FUNCTION_MARKER(0x80067F5C, "SLUS_004.02");
    rec = camera_state.return_track;
    kind = rec->kind;
    if (kind != 0 && kind != 1)
    {
        camera_reset();
        return;
    }
    if (!kind)
        distance = camera_divide(distance * 114, 128);
    if (reset)
    {
        heading = camera_actor_heading(actor, opponent);
        random = randPSX();
        rec = camera_state.return_track;
        pitch = (uint32)rec->pitch[random & 3] << 6;
        random = randPSX();
        rec = camera_state.return_track;
        offset = (uint32)rec->yaw[random & 3] << 6;
        if ((sint16)camera_state.track_policy)
            pitch = 0;
        if ((sint16)camera_state.action_dir)
            yaw = heading - offset;
        else
            yaw = heading + offset;
        camera_state.action_angle = (yaw);
        camera_state.action_offset = (pitch);
    }
    else
    {
        pitch = camera_state.action_offset;
        yaw = camera_state.action_angle;
    }
    if (!kind)
    {
        camera_fit_view(pitch, yaw, reset, distance, 1);
        return;
    }
    factor = camera_divide((uint32)(sint16)(camera_state.return_ticks) << 12, ((sint16)(camera_state.return_duration))) - 1024;
    if ((sint32)factor <= 0)
        factor = 0;
    rec = camera_state.return_track;
    start = rec->start_radius;
    end = rec->end_radius;
    radius = camera_divide((start - end) * factor, 4096) + end;
    radius = camera_divide(radius * (uint32)camera_state.focal_distance, 750);
    pitch_idx = pitch;
    if ((sint32)pitch_idx < 0)
        pitch_idx += 63;
    pitch_idx = (uint32)((sint32)pitch_idx >> 5) & 0x1FFE;
    s_pitch = rsin((pitch_idx) >> 1);
    c_pitch = rcos((pitch_idx) >> 1);
    yaw_idx = (camera_divide(yaw, 64) + 1024) & 0xFFF;
    yaw_idx *= 2;
    c_yaw = rcos((yaw_idx) >> 1);
    s_yaw = rsin((yaw_idx) >> 1);
    offset = camera_divide(radius * c_yaw, 4096);
    offset = camera_divide(offset * c_pitch, 4096);
    x = (uint32)camera_state.return_anchor.x - offset;
    y = (uint32)camera_state.return_anchor.y - camera_divide(radius * s_pitch, 4096);
    offset = camera_divide(radius * s_yaw, 4096);
    offset = camera_divide(offset * c_pitch, 4096);
    z = (uint32)camera_state.return_anchor.z - offset;
    focal = camera_state.focal_distance;
    target_x = (camera_state.return_anchor.x);
    target_y = (camera_state.return_anchor.y);
    target_z = (camera_state.return_anchor.z);
    camera_build_view(&camera, x, y, z, target_x, target_y, target_z, focal);
    camera_write_view(camera.word[0], camera.word[1], camera.word[2], camera.word[3], camera.word[4], camera.word[5], 1);
}

static uint32 camera_prepare_return(void)
{
    const CAMERA_RETURN_TRACK *context;
    FUNCTION_MARKER(0x80067F08, "SLUS_004.02");
    context = camera_state.return_track;
    camera_state.track_kind = (sint16)1;
    return context->prepare_ticks;
}

static uint32 camera_return_blend_duration(void)
{
    const CAMERA_RETURN_TRACK *context;
    FUNCTION_MARKER(0x80067F28, "SLUS_004.02");
    context = camera_state.return_track;
    return context->blend_ticks;
}

static uint32 camera_return_interval(void)
{
    const CAMERA_RETURN_TRACK *context;
    uint32 first, second;
    FUNCTION_MARKER(0x80067F40, "SLUS_004.02");
    context = camera_state.return_track;
    first = context->total_ticks;
    second = context->blend_ticks;
    return first - second;
}

static void camera_bind_actor_anchors(void)
{
    FUNCTION_MARKER(0x80067CC4, "SLUS_004.02");
    camera_state.actor_hit_anchor[0] = &actor_contact_state.sel_result[0];
    camera_state.actor_hit_anchor[1] = &actor_contact_state.sel_result[1];
    camera_state.actor_hit_anchor[2] = &actor_contact_state.sel_result[2];
}

static void camera_copy_view(CAMERA_VIEW *dst, uint32 idx)
{
    const CAMERA_VIEW *src = &camera_state.view[idx];
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 fourth;
    FUNCTION_MARKER(0x80063FD4, "SLUS_004.02");
    first = src->word[0];
    second = src->word[1];
    third = src->word[2];
    fourth = src->word[3];
    dst->word[0] = first;
    dst->word[1] = second;
    dst->word[2] = third;
    dst->word[3] = fourth;
    first = src->word[4];
    second = src->word[5];
    dst->word[4] = first;
    dst->word[5] = second;
}

void camera_write_view(sint32 x, sint32 y, sint32 z, sint32 pitch, sint32 yaw, sint32 distance, uint32 idx)
{
    CAMERA_VIEW *rec = &camera_state.view[idx];
    FUNCTION_MARKER(0x80064020, "SLUS_004.02");
    rec->word[0] = (x);
    rec->word[1] = (y);
    rec->word[2] = (z);
    rec->word[3] = (pitch);
    rec->word[4] = (yaw);
    rec->word[5] = (distance);
}

void camera_apply_view(uint32 idx)
{
    CAMERA_VIEW *camera = &camera_state.view[idx];
    uint32 x;
    uint32 y;
    uint32 z;
    sint32 pitch;
    sint32 yaw;
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 fourth;
    FUNCTION_MARKER(0x80064080, "SLUS_004.02");
    x = camera->word[0];
    pitch = camera->data.pitch;
    y = camera->word[1];
    yaw = camera->data.yaw;
    z = camera->word[2];
    first = camera->word[0];
    second = camera->word[1];
    third = camera->word[2];
    fourth = camera->word[3];
    camera_state.view[3].word[0] = (first);
    camera_state.view[3].word[1] = (second);
    camera_state.view[3].word[2] = (third);
    camera_state.view[3].word[3] = (fourth);
    first = camera->word[4];
    second = camera->word[5];
    camera_state.view[3].word[4] = (first);
    camera_state.view[3].word[5] = (second);
    camera_state.transform.data.pos.x = (x);
    camera_state.transform.data.pos.y = (y);
    camera_state.transform.data.pos.z = (z);
    camera_state.transform.data.pitch = ((uint32)(pitch / 64));
    camera_state.transform.data.yaw = ((uint32)(yaw / 64));
    camera_set_proj_distance(camera->data.distance);
}

static void camera_snapshot_view(uint32 idx)
{
    const CAMERA_VIEW *src;
    uint32 first, second, third, fourth;
    FUNCTION_MARKER(0x8006460C, "SLUS_004.02");
    src = &camera_state.view[idx];
    first = src->word[0];
    second = src->word[1];
    third = src->word[2];
    fourth = src->word[3];
    camera_state.view[4].word[0] = (first);
    camera_state.view[4].word[1] = (second);
    camera_state.view[4].word[2] = (third);
    camera_state.view[4].word[3] = (fourth);
    first = src->word[4];
    second = src->word[5];
    camera_state.view[4].word[4] = (first);
    camera_state.view[4].word[5] = (second);
}

void camera_init_views(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 idx;
    uint32 scale;
    FUNCTION_MARKER(0x80065ED8, "SLUS_004.02");
    camera_init_proj();
    camera_update_actor_samples(actor, opponent, 0);
    camera_update_actor_samples(actor, opponent, 0);
    for (idx = 0; idx < 5; ++idx)
    {
        CAMERA_TRACKING *tracking = &camera_state.tracking[idx];
        tracking->reset_word[0] = (uint16)0;
        tracking->reset_word[1] = (uint16)0;
        tracking->depth_vel = (0);
        tracking->width_depth_offset = (0);
        tracking->depth_offset = (0);
        tracking->pos_changed = (uint16)0;
        tracking->yaw_vel = (0);
        tracking->yaw_offset = (0);
        tracking->turn_phase = (uint16)0;
        tracking->yaw_error = (0);
        tracking->pitch_target = (0);
        tracking->pitch_offset = (0);
        tracking->pitch_vel = (0);
        tracking->turn_ticks = (uint16)0;
    }
    scale = camera_state.focal_distance;
    for (idx = 0; idx < 2; ++idx)
    {
        CAMERA_VIEW *camera = &camera_state.view[idx];
        camera->word[0] = (0);
        camera->word[1] = (0xFFFFFA56);
        camera->word[2] = (0xFFFFE0C0);
        camera->word[3] = (0);
        camera->word[4] = (0);
        camera->word[5] = (scale);
    }
}

void camera_init_view_cycle(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    sint32 remainder;
    uint32 val;
    FUNCTION_MARKER(0x800690A0, "SLUS_004.02");
    remainder = (sint16)camera_state.cycle_idx % 4;
    camera_state.cycle_idx = ((uint16)remainder);
    val = camera_cycle_phases[remainder + 3];
    camera_state.cycle_phase = ((uint16)val);
    camera_init_views(actor, opponent);
}

void camera_init_intro(uint32 advance, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 val;
    sint32 remainder;
    uint32 duration;
    FUNCTION_MARKER(0x80068394, "SLUS_004.02");
    if (advance)
    {
        sint32 restricted = (sint16)camera_state.track_policy;
        do
        {
            val = camera_state.intro_sequence + 1;
            camera_state.intro_sequence = val;
            remainder = (sint32)val % 10;
            camera_state.intro_pattern = (sint16)((uint32)remainder);
        } while (restricted && (sint16)remainder >= 8);
    }
    else
    {
        val = camera_state.intro_sequence;
        remainder = (sint32)val % 10;
        camera_state.intro_pattern = (sint16)((uint32)remainder);
    }
    duration = round_state.number == 1 ? 120 : 53;
    camera_state.intro_duration = (sint16)duration;
    camera_state.intro_ticks = (uint16)duration;
    camera_update_ordinary(actor, opponent, 1, 5517);
    camera_copy_view(&camera_state.intro_base, 0);
}

static void camera_transform_relative(uint32 x, uint32 y, uint32 z, uint32 c_yaw, uint32 s_yaw, uint32 c_pitch, uint32 s_pitch, uint32 *output)
{
    uint32 depth = camera_divide(s_yaw * x + c_yaw * z, 4096);
    output[0] = camera_divide(c_yaw * x - s_yaw * z, 4096);
    output[2] = camera_divide(c_pitch * depth - s_pitch * y, 4096);
    output[1] = camera_divide(s_pitch * depth + c_pitch * y, 4096);
}

static void camera_fit_view(uint32 pitch, uint32 yaw, uint32 reset, uint32 distance, uint32 camera_idx)
{
    CAMERA_VIEW *camera = &camera_state.view[camera_idx];
    CAMERA_TRACKING *tracking = &camera_state.tracking[camera_idx];
    uint32 focal;
    CAMERA_VIEW saved;
    uint32 target[3];
    uint32 proj[2][3];
    uint32 depths[2];
    uint32 third_pos[3];
    uint32 third_proj[3];
    uint32 adjust[4] = {0, 0, 0, 0};
    uint32 idx;
    uint32 angle;
    uint32 s_pitch;
    uint32 c_pitch;
    uint32 s_yaw;
    uint32 c_yaw;
    uint32 center_x;
    uint32 center_z;
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 val;
    uint32 left;
    uint32 right;
    uint32 scr_left;
    uint32 scr_right;
    uint32 upper;
    uint32 lower;
    uint32 near_edge;
    uint32 far_edge;
    uint32 shift;
    uint32 smoothing;
    uint32 vertical;
    const uint32 *third;
    uint32 height;
    uint32 depth;
    uint32 ground_y;
    uint32 ground_depth;
    uint32 view_distance;
    uint32 limit;
    uint32 elevation;
    uint32 denominator;
    uint32 delta;
    uint32 velocity;
    uint32 final_x;
    uint32 final_y;
    uint32 final_z;
    uint32 delta_pitch;
    uint32 delta_yaw;
    FUNCTION_MARKER(0x80064E10, "SLUS_004.02");
    focal = (sint32)camera_state.focal_distance;
    if ((sint32)distance < 801)
        distance = 800;
    for (idx = 0; idx < 6; ++idx)
        saved.word[idx] = camera->word[idx];
    angle = 0 - pitch;
    if ((sint32)angle < 0)
        angle += 63;
    angle = (uint32)((sint32)angle >> 5) & 0x1FFE;
    s_pitch = rsin((angle) >> 1);
    c_pitch = rcos((angle) >> 1);
    angle = 0 - yaw;
    if ((sint32)angle < 0)
        angle += 63;
    angle = (uint32)((sint32)angle >> 5) & 0x1FFE;
    x = (camera_state.actor_sample[0].pos.x);
    z = (camera_state.actor_sample[1].pos.x);
    s_yaw = rsin((angle) >> 1);
    c_yaw = rcos((angle) >> 1);
    center_x = camera_divide(x + z, 2);
    x = (camera_state.actor_sample[0].pos.z);
    z = (camera_state.actor_sample[1].pos.z);
    center_z = camera_divide(x + z, 2);
    if (reset)
    {
        angle = yaw + 196608;
        if ((sint32)angle < 0)
            angle += 63;
        angle = (uint32)((sint32)angle >> 5) & 0x1FFE;
        z = rcos((angle) >> 1);
        x = rsin((angle) >> 1);
        target[0] = center_x + camera_divide(distance * z, 4096);
        target[2] = center_z + camera_divide(distance * x, 4096);
    }
    else
    {
        angle = (yaw - saved.word[4]) & 0x3FFFF;
        if (angle & 0x20000)
            angle |= 0xFFFC0000;
        if ((sint32)angle < 0)
            angle += 63;
        angle = (uint32)((sint32)angle >> 5) & 0x1FFE;
        z = rcos((angle) >> 1);
        x = rsin((angle) >> 1);
        y = saved.word[0] - center_x;
        val = saved.word[2] - center_z;
        target[0] = center_x + camera_divide(z * y - x * val, 4096);
        target[2] = center_z + camera_divide(x * y + z * val, 4096);
    }
    target[1] = saved.word[1];
    for (idx = 0; idx < 2; ++idx)
    {
        const CAMERA_ACTOR_SAMPLE *sample = &camera_state.actor_sample[idx];
        x = (uint32)sample->pos.x - target[0];
        z = (uint32)sample->pos.z - target[2];
        y = (uint32)sample->pos.y - target[1];
        depths[idx] = camera_divide(s_yaw * x + c_yaw * z, 4096);
        camera_transform_relative(x, y, z, c_yaw, s_yaw, c_pitch, s_pitch, proj[idx]);
    }
    if (match_control.session.mode == 7)
    {
        third = ball_get_pos();
        for (idx = 0; idx < 3; ++idx)
            third_pos[idx] = third[idx];
        camera_transform_relative(third_pos[0] - target[0], third_pos[1] - target[1], third_pos[2] - target[2], c_yaw, s_yaw, c_pitch, s_pitch, third_proj);
    }
    val = camera_divide(depths[0] + depths[1], 2);
    ground_depth = camera_divide(c_pitch * val - s_pitch * (0 - 450 - target[1]), 4096);
    view_distance = distance;
    shift = distance - ground_depth;
    adjust[2] -= shift;
    proj[1][2] += shift;
    proj[0][2] += shift;
    ground_y = camera_divide(s_pitch * val + c_pitch * (0 - 450 - target[1]), 4096);
    if (match_control.session.mode == 7)
    {
        if ((sint32)proj[0][0] >= (sint32)proj[1][0])
        {
            if ((sint32)third_proj[0] < (sint32)proj[1][0])
            {
                proj[1][0] = third_proj[0] - 150;
                proj[1][2] = third_proj[2];
            }
            else if ((sint32)proj[0][0] < (sint32)third_proj[0])
            {
                proj[0][0] = third_proj[0] + 150;
                proj[0][2] = third_proj[2];
            }
        }
        else if ((sint32)third_proj[0] < (sint32)proj[0][0])
        {
            proj[0][0] = third_proj[0] - 150;
            proj[0][2] = third_proj[2];
        }
        else if ((sint32)proj[1][0] < (sint32)third_proj[0])
        {
            proj[1][0] = third_proj[0] + 150;
            proj[1][2] = third_proj[2];
        }
    }
    if ((sint32)proj[0][0] >= (sint32)proj[1][0])
    {
        left = 1;
        right = 0;
    }
    else
    {
        left = 0;
        right = 1;
    }
    scr_left = camera_divide((proj[left][0] - 150) * focal, proj[left][2]);
    scr_right = camera_divide((proj[right][0] + 150) * focal, proj[right][2]);
    proj[left][0] -= 150;
    proj[right][0] += 150;
    if ((sint32)(scr_right - scr_left) < 281)
    {
        near_edge = camera_divide(48 * proj[right][2], focal);
        far_edge = camera_divide((0 - 48) * proj[left][2], focal);
        if (reset || (sint32)(near_edge - (proj[right][0] - proj[left][0])) < (sint32)far_edge)
        {
            val = camera_divide((proj[right][0] - proj[left][0]) * proj[left][2], proj[left][2] + proj[right][2]);
            adjust[0] = camera_divide(proj[left][0] + val, 8);
        }
        else if ((sint32)scr_left < -48)
        {
            adjust[0] += camera_divide(proj[left][0] - far_edge, 8);
        }
        else if ((sint32)scr_right >= 49)
        {
            adjust[0] += camera_divide(proj[right][0] - near_edge, 8);
        }
        if (reset)
        {
            tracking->width_depth_offset = (0);
        }
        else
        {
            val = (tracking->width_depth_offset);
            smoothing = 0;
            if ((sint32)val < 0)
                smoothing = val - camera_divide(val, 32);
            else if ((sint32)val > 0)
                smoothing = val - camera_divide(val, 8);
            tracking->width_depth_offset = (smoothing);
            adjust[2] += smoothing;
            view_distance -= smoothing;
            proj[0][2] -= smoothing;
            proj[1][2] -= smoothing;
        }
    }
    else
    {
        val = focal * (proj[right][0] - proj[left][0]);
        depth = camera_divide(val - 140 * (proj[right][2] - proj[left][2]), 280);
        shift = proj[left][2] - depth;
        if (!reset)
        {
            val = (tracking->width_depth_offset);
            if ((sint32)val >= (sint32)shift)
                shift = val - camera_divide(val - shift, 8);
            else
                shift = val + camera_divide(shift - val, 32);
        }
        tracking->width_depth_offset = (shift);
        adjust[2] += shift;
        adjust[0] = camera_divide(proj[left][0] - camera_divide((0 - 140) * depth, focal), 8);
        proj[0][2] -= shift;
        proj[1][2] -= shift;
        view_distance -= shift;
    }
    upper = camera_divide(proj[0][1] * focal, proj[0][2]);
    lower = camera_divide(proj[1][1] * focal, proj[1][2]);
    if ((sint32)upper >= (sint32)lower)
    {
        height = proj[1][1];
        depth = proj[1][2];
        val = (uint32)camera_state.actor_sample[1].pos.y * c_pitch;
    }
    else
    {
        height = proj[0][1];
        depth = proj[0][2];
        val = (uint32)camera_state.actor_sample[0].pos.y * c_pitch;
    }
    elevation = camera_divide(val, 4096);
    if (match_control.session.mode == 7 && (sint32)third_proj[1] < (sint32)height)
    {
        depth = third_proj[2];
        height = third_proj[1];
        elevation = camera_divide(third_pos[1] * c_pitch, 4096);
    }
    limit = 100;
    if (camera_idx == 1 && (sint32)pitch < 0)
        limit = 128;
    vertical = 0;
    if (camera_idx == 1 && (sint32)pitch > 0)
    {
        if ((sint32)elevation >= -1000)
            vertical = camera_divide(368 * (elevation + 1000), 640);
        if (!reset)
        {
            val = camera_state.vertical_fit_offset;
            if ((sint32)val >= (sint32)vertical)
            {
                if ((sint32)vertical < (sint32)val && (sint32)(val - vertical) >= 29)
                    vertical = val - 28;
            }
            else if ((sint32)(vertical - val) >= 29)
            {
                vertical = val + 28;
            }
        }
        camera_state.vertical_fit_offset = vertical;
    }
    val = limit - camera_divide(450 * focal, distance);
    denominator = camera_divide(c_pitch * val, 4096);
    delta = camera_divide((0 - 112) * (depth - view_distance) - focal * (height - ground_y), denominator + 112) - view_distance;
    if ((sint32)delta < 0)
        delta = 0;
    if (reset)
    {
        delta = 0;
        tracking->depth_vel = (0);
    }
    else
    {
        val = (tracking->depth_offset);
        if ((sint32)delta > (sint32)val)
        {
            velocity = delta - val;
            if ((sint32)velocity >= 801)
                velocity = 800;
            velocity = camera_divide(velocity, 8);
            val = (tracking->depth_offset);
            tracking->depth_vel = (velocity);
            delta = val + velocity;
        }
        else if ((sint32)delta < (sint32)val)
        {
            shift = val - delta;
            if ((sint32)shift >= 1201)
                shift = 1200;
            velocity = camera_divide(8 * (16 * shift - shift), 128) - shift;
            val = (tracking->depth_offset);
            tracking->depth_vel = (velocity);
            delta = val + velocity;
        }
    }
    tracking->depth_offset = (delta);
    if ((sint32)delta > 0)
    {
        adjust[2] -= delta;
        proj[0][2] += delta;
        proj[1][2] += delta;
        view_distance += delta;
    }
    if (camera_idx == 0)
    {
        val = camera_divide(delta * c_pitch, 4096);
        val = camera_divide(val * focal, distance);
        denominator += camera_divide(val, 16);
    }
    adjust[1] = ground_y - camera_divide(denominator * view_distance, focal) + vertical;
    angle = pitch;
    if ((sint32)angle < 0)
        angle += 63;
    angle = (uint32)((sint32)angle >> 5) & 0x1FFE;
    s_pitch = rsin((angle) >> 1);
    c_pitch = rcos((angle) >> 1);
    angle = yaw;
    if ((sint32)angle < 0)
        angle += 63;
    angle = (uint32)((sint32)angle >> 5) & 0x1FFE;
    s_yaw = rsin((angle) >> 1);
    c_yaw = rcos((angle) >> 1);
    y = camera_divide(adjust[2] * s_pitch + adjust[1] * c_pitch, 4096);
    z = camera_divide(adjust[2] * c_pitch - adjust[1] * s_pitch, 4096);
    final_x = target[0] + camera_divide(adjust[0] * c_yaw - z * s_yaw, 4096);
    final_y = target[1] + y;
    final_z = target[2] + camera_divide(adjust[0] * s_yaw + z * c_yaw, 4096);
    if (reset)
    {
        saved.word[0] = final_x;
        saved.word[1] = final_y;
        saved.word[2] = final_z;
        saved.word[3] = pitch;
        saved.word[4] = yaw;
    }
    else
    {
        x = final_x - saved.word[0];
        y = final_y - saved.word[1];
        z = final_z - saved.word[2];
        delta_pitch = pitch - saved.word[3];
        delta_yaw = yaw - saved.word[4];
        delta_pitch = (delta_pitch & 0x20000) ? (delta_pitch | 0xFFFC0000) : (delta_pitch & 0x3FFFF);
        delta_yaw = (delta_yaw & 0x20000) ? (delta_yaw | 0xFFFC0000) : (delta_yaw & 0x3FFFF);
        if (camera_idx == 0)
            camera_state.tracking[0].pos_changed = (uint16)((sint32)(x * x + z * z) >= 1001);
        saved.word[0] += x;
        saved.word[1] += y;
        saved.word[2] += z;
        saved.word[3] += delta_pitch;
        saved.word[4] += delta_yaw;
    }
    for (idx = 0; idx < 6; ++idx)
        camera->word[idx] = (saved.word[idx]);
}

static uint32 camera_turn_view(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 *output, uint32 reset, uint32 camera_idx)
{
    const ACTOR_RENDER_ACTOR *render_actor = &actor_render_state.actor[(uint32)(actor - actor_identity)];
    const ACTOR_RENDER_ACTOR *render_opponent = &actor_render_state.actor[(uint32)(opponent - actor_identity)];
    CAMERA_VIEW camera_snapshot;
    const CAMERA_VIEW *view = &camera_state.view[camera_idx];
    uint32 idx;
    CAMERA_TRACKING *tracking = &camera_state.tracking[camera_idx];
    uint32 second_x;
    uint32 first_x;
    uint32 second_z;
    uint32 first_z;
    sint32 first_side;
    sint32 second_side;
    uint32 angle;
    uint32 difference;
    uint32 mag;
    sint32 dir = 0;
    sint32 adjust = 0;
    sint32 phase;
    FUNCTION_MARKER(0x80064810, "SLUS_004.02");
    for (idx = 0; idx < 6; ++idx)
        camera_snapshot.word[idx] = view->word[idx];
    second_x = (camera_state.actor_sample[1].pos.x);
    first_x = (camera_state.actor_sample[0].pos.x);
    first_side = (sint16)render_actor->scr.x;
    second_z = (camera_state.actor_sample[1].pos.z);
    first_z = (camera_state.actor_sample[0].pos.z);
    second_side = (sint16)render_opponent->scr.x;
    angle = (sint32)(sint16)geometry_dir_angle12(second_x - first_x, second_z - first_z);
    if (first_side >= second_side)
        angle = (angle + 2048) & 0xFFF;
    angle <<= 6;
    difference = angle - camera_snapshot.word[4];
    difference = difference & 0x20000 ? difference | 0xFFFC0000 : difference & 0x3FFFF;
    mag = difference;
    if ((sint32)difference > 0)
        dir = 1;
    else if ((sint32)difference < 0)
    {
        mag = 0 - difference;
        dir = -1;
    }
    if (reset)
    {
        tracking->yaw_offset = (0);
        tracking->yaw_vel = (0);
        tracking->reset_word[0] = (uint16)0;
        tracking->reset_word[1] = (uint16)0;
        tracking->pitch_target = (0);
        tracking->pitch_offset = (0);
        tracking->pitch_vel = (0);
        *output = angle;
        return reset;
    }
    if (camera_idx || (sint32)mag > 109226 || actor_contact_state.first_actor_distance < 200)
    {
        tracking->reset_word[0] = (uint16)0;
        tracking->reset_word[1] = (uint16)0;
        *output = camera_snapshot.word[4];
        return 0;
    }
    phase = (sint16)tracking->turn_phase;
    if (!phase)
    {
        if ((sint32)mag < 3640)
            tracking->turn_ticks = (uint16)0;
        else
            tracking->turn_ticks = (uint16)(tracking->turn_ticks + 1);
        if ((sint16)tracking->turn_ticks > 0)
        {
            uint32 velocity;
            tracking->turn_phase = (uint16)1;
            velocity = (tracking->yaw_vel);
            tracking->turn_ticks = (uint16)0;
            tracking->yaw_vel = (velocity + (uint32)dir * 1536);
        }
    }
    else if (phase == 1)
    {
        uint32 pos;
        uint32 velocity;
        ACTOR_ANIMATION_REFERENCE first_resource;
        ACTOR_ANIMATION_REFERENCE second_resource;
        uint32 first_kind;
        uint32 second_kind;
        sint32 factor = -1;
        if ((sint32)mag < 14564)
        {
            uint32 decay;
            pos = (tracking->yaw_offset);
            velocity = (tracking->yaw_vel);
            decay = pos * 14;
            tracking->yaw_vel = (velocity - (uint32)((sint32)velocity / 2));
            tracking->yaw_offset = (pos - (uint32)((sint32)decay / 128));
            velocity = (uint32)tracking->yaw_vel + (uint32)dir * 768;
            tracking->yaw_vel = (velocity);
            if ((sint32)mag < 3641)
            {
                uint32 timer = tracking->turn_ticks;
                tracking->yaw_vel = (velocity - (uint32)((sint32)velocity / 2));
                ++timer;
                tracking->turn_ticks = (uint16)timer;
                if ((sint16)timer >= 32)
                {
                    tracking->yaw_offset = (0);
                    tracking->turn_phase = (uint16)0;
                    tracking->turn_ticks = (uint16)0;
                }
            }
            else
            {
                tracking->turn_ticks = (uint16)0;
            }
        }
        else if (dir > 0)
        {
            tracking->yaw_vel = ((uint32)(tracking->yaw_vel) + 1536);
        }
        else if (dir < 0)
        {
            tracking->yaw_vel = ((uint32)(tracking->yaw_vel) - 1536);
        }
        pos = (tracking->yaw_offset);
        velocity = (tracking->yaw_vel);
        tracking->yaw_offset = (pos + velocity);
        first_resource = actor_motion.playback[0].animation;
        second_resource = actor_motion.playback[1].animation;
        first_kind = ((uint8)animation_record_field(actor_motion_animation_view(&first_resource), flags));
        second_kind = ((uint8)animation_record_field(actor_motion_animation_view(&second_resource), flags));
        if (first_kind == 39 || second_kind == 39)
            factor = 512;
        else if (first_kind == 40 || second_kind == 40)
            factor = 384;
        else if (first_kind == 41 || second_kind == 41)
            factor = 128;
        else if (first_kind == 42 || second_kind == 42)
            factor = 64;
        if (factor > 0)
        {
            sint32 limit = (56784 * factor) / 256;
            pos = (tracking->yaw_offset);
            if ((sint32)pos > limit)
            {
                velocity = (tracking->yaw_vel);
                tracking->yaw_vel = (velocity - 1536);
                tracking->yaw_offset = ((uint32)limit);
            }
            else if ((sint32)pos < -limit)
            {
                velocity = (tracking->yaw_vel);
                tracking->yaw_vel = (velocity + 1536);
                tracking->yaw_offset = ((uint32)-limit);
            }
        }
        else
        {
            pos = (tracking->yaw_offset);
            if ((sint32)pos > 56784)
            {
                velocity = (tracking->yaw_vel);
                tracking->yaw_offset = (56784);
                tracking->yaw_vel = (velocity - 1536);
            }
            else if ((sint32)pos < -56784)
            {
                velocity = (tracking->yaw_vel);
                tracking->yaw_offset = (sint32)0xFFFF2230;
                tracking->yaw_vel = (velocity + 1536);
            }
        }
        adjust = tracking->yaw_offset / 64;
    }
    else
    {
        game_exit(1);
    }
    tracking->yaw_error = (mag);
    if (!camera_idx)
    {
        if ((sint32)mag < 14563)
        {
            camera_state.tracking[0].pitch_target = (0);
        }
        else
        {
            uint32 numerator = (mag - 14563) << 12;
            sint32 coord = (sint32)numerator / 50973;
            uint32 lookup;
            uint32 scaled;
            if (coord < 0)
                coord += 255;
            lookup = (uint32)(coord >> 7) & 0x1FFE;
            scaled = (uint32)rsin(lookup >> 1) * 279616;
            camera_state.tracking[0].pitch_target = ((uint32)((sint32)scaled / 4096));
        }
        if ((sint16)camera_state.tracking[0].pos_changed)
        {
            uint32 cur = (camera_state.tracking[0].pitch_offset);
            uint32 target = (camera_state.tracking[0].pitch_target);
            sint32 step = (sint32)(target - cur) / 16;
            if (step > 256)
                step = 256;
            else if (step < -256)
                step = -256;
            cur = (camera_state.tracking[0].pitch_offset);
            camera_state.tracking[0].pitch_vel = ((uint32)step);
            camera_state.tracking[0].pitch_offset = (cur + (uint32)step);
        }
        else
        {
            camera_state.tracking[0].pitch_vel = (0);
        }
    }
    *output = camera_snapshot.word[4] + (uint32)adjust;
    return 0;
}

static void camera_update_ordinary(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 mode, uint32 distance)
{
    uint32 angle;
    uint32 result;
    uint32 offset;
    FUNCTION_MARKER(0x80066084, "SLUS_004.02");
    result = camera_turn_view(actor, opponent, &angle, mode, 0);
    if (match_control.session.mode == 7)
    {
        offset = 0;
        angle = 0;
    }
    else
    {
        offset = (camera_state.tracking[0].pitch_offset);
    }
    camera_fit_view(offset, angle, result, distance, 0);
}

static void camera_update_orbit(uint32 reset)
{
    uint32 random, velocity, angle, offset;
    sint32 mode, val;
    FUNCTION_MARKER(0x80068BA8, "SLUS_004.02");
    if ((sint32)reset < 0)
    {
        mode = (sint16)camera_state.track_policy;
        if (mode == 0 || mode == 1 || mode == 2)
        {
            random = randPSX();
            random &= mode == 0 ? 7 : mode == 1 ? 3 : 1;
            val = orbit_pitch[random];
            if (mode == 1)
                val /= 2;
            else if (mode == 2)
                val /= 4;
            camera_state.orbit_pitch = ((uint32)val);
        }
        random = randPSX();
        camera_state.orbit_yaw = ((random & 0xFFF) << 6);
        random = randPSX();
        val = orbit_yaw_vel[random & 1];
        camera_state.orbit_yaw_vel = ((uint32)val);
    }
    camera_state.track_key = (0xFFFFFFFF);
    velocity = (camera_state.orbit_yaw_vel);
    angle = camera_state.orbit_yaw;
    offset = (camera_state.orbit_pitch);
    angle = (angle + velocity) & 0x3FFFF;
    camera_state.orbit_yaw = (angle);
    camera_fit_view(offset, angle, 1, 6130, 0);
}

static void camera_build_view(CAMERA_VIEW *camera, uint32 x, uint32 y, uint32 z, uint32 target_x, uint32 target_y, uint32 target_z, sint32 distance)
{
    uint32 delta_x;
    uint32 delta_y;
    uint32 delta_z;
    uint32 horizontal;
    uint32 angle;
    uint32 result;
    FUNCTION_MARKER(0x80063EEC, "SLUS_004.02");
    camera->word[0] = x;
    camera->word[1] = y;
    camera->word[2] = z;
    delta_x = target_x - x;
    delta_y = target_y - y;
    delta_z = target_z - z;
    horizontal = geometry_integer_sqrt(delta_x * delta_x + delta_z * delta_z);
    angle = geometry_dir_angle12(horizontal, delta_y);
    camera->word[3] = (uint32)(sint32)(sint16)angle << 6;
    angle = geometry_dir_angle12(delta_z, 0 - delta_x);
    result = (uint32)(sint32)(sint16)angle << 6;
    camera->word[4] = result;
    if (distance > 0)
        camera->word[5] = distance;
}

static void camera_blend_pair(uint32 x0, uint32 y0, uint32 z0, uint32 pitch0, uint32 yaw0, uint32 focal0, uint32 x1, uint32 y1, uint32 z1, uint32 pitch1, uint32 yaw1, uint32 focal1, uint32 weight)
{
    CAMERA_ANCHOR pos0, pos1;
    uint32 target[3], pos[3], delta[3];
    uint32 len0, len1, len, other, product, difference, pitch, yaw;
    uint32 idx, s_pitch, c_pitch, s_yaw, c_yaw, offset, focal;
    uint32 output_pitch, output_yaw, row;
    FUNCTION_MARKER(0x80064170, "SLUS_004.02");
    other = 4096 - weight;
    len0 = camera_offset_pos(x0, y0, z0, pitch0, yaw0, &pos0);
    len1 = camera_offset_pos(x1, y1, z1, pitch1, yaw1, &pos1);
    product = len0 * weight + len1 * other;
    len = ((sint32)product / 4096);
    product = (uint32)pos0.x * weight + (uint32)pos1.x * other;
    target[0] = ((sint32)product / 4096);
    product = (uint32)pos0.y * weight + (uint32)pos1.y * other;
    target[1] = ((sint32)product / 4096);
    product = (uint32)pos0.z * weight + (uint32)pos1.z * other;
    target[2] = ((sint32)product / 4096);
    difference = pitch1 - pitch0;
    difference = (difference & 0x20000) ? (difference | 0xFFFC0000) : (difference & 0x3FFFF);
    product = difference * other;
    pitch = pitch0 + (uint32)((sint32)product / 4096);
    difference = yaw1 - yaw0;
    difference = (difference & 0x20000) ? (difference | 0xFFFC0000) : (difference & 0x3FFFF);
    product = difference * other;
    yaw = yaw0 + (uint32)((sint32)product / 4096);
    idx = pitch;
    if ((sint32)idx < 0)
        idx += 63;
    idx = (uint32)((sint32)idx >> 5) & 0x1FFE;
    s_pitch = rsin((idx) >> 1);
    c_pitch = rcos((idx) >> 1);
    idx = yaw;
    if ((sint32)idx < 0)
        idx += 63;
    idx = (((uint32)((sint32)idx >> 6) + 1024) & 0xFFF) * 2;
    c_yaw = rcos((idx) >> 1);
    s_yaw = rsin((idx) >> 1);
    product = len * c_yaw;
    offset = ((sint32)product / 4096);
    product = offset * c_pitch;
    pos[0] = target[0] - (uint32)((sint32)product / 4096);
    product = len * s_pitch;
    pos[1] = target[1] - (uint32)((sint32)product / 4096);
    product = len * s_yaw;
    offset = ((sint32)product / 4096);
    product = offset * c_pitch;
    pos[2] = target[2] - (uint32)((sint32)product / 4096);
    product = focal0 * weight + focal1 * other;
    focal = ((sint32)product / 4096);
    for (row = 0; row < 3; ++row)
        delta[row] = target[row] - pos[row];
    product = delta[0] * delta[0] + delta[2] * delta[2];
    len = geometry_integer_sqrt(product);
    output_pitch = ((sint32)(sint16)geometry_dir_angle12(len, delta[1]) * 64);
    output_yaw = ((sint32)(sint16)geometry_dir_angle12(delta[2], 0 - delta[0]) * 64);
    camera_state.view[3].word[0] = (pos[0]);
    camera_state.view[3].word[1] = (pos[1]);
    camera_state.view[3].word[2] = (pos[2]);
    camera_state.view[3].word[3] = (output_pitch);
    camera_state.view[3].word[4] = (output_yaw);
    camera_state.view[3].word[5] = (focal);
    camera_apply_view(3);
    camera_set_proj_distance(focal);
}

static uint32 camera_offset_pos(uint32 x, uint32 y, uint32 z, uint32 pitch, uint32 yaw, CAMERA_ANCHOR *output)
{
    uint32 idx, pitch_s, pitch_c, yaw_s, yaw_c;
    uint32 dx, dy, dz, first_sq, second_sq, first_distance, distance, component;
    FUNCTION_MARKER(0x80063D00, "SLUS_004.02");
    yaw += 0x10000;
    if ((sint32)pitch < 0)
        pitch += 63;
    idx = ((uint32)((sint32)pitch >> 5)) & 0x1FFE;
    pitch_s = rsin((idx) >> 1);
    pitch_c = rcos((idx) >> 1);
    if ((sint32)yaw < 0)
        yaw += 63;
    dx = (uint32)camera_state.actor_sample[0].pos.x - x;
    dy = (uint32)camera_state.actor_sample[0].pos.y - y;
    dz = (uint32)camera_state.actor_sample[0].pos.z - z;
    first_sq = dx * dx + dy * dy + dz * dz;
    dx = (uint32)camera_state.actor_sample[1].pos.x - x;
    dy = (uint32)camera_state.actor_sample[1].pos.y - y;
    second_sq = dx * dx + dy * dy + dz * dz;
    idx = ((uint32)((sint32)yaw >> 5)) & 0x1FFE;
    yaw_s = rsin((idx) >> 1);
    yaw_c = rcos((idx) >> 1);
    first_distance = geometry_integer_sqrt(first_sq);
    distance = (first_distance + geometry_integer_sqrt(second_sq)) >> 1;
    component = ((sint32)(distance * yaw_c) / 4096);
    component = ((sint32)(component * pitch_c) / 4096);
    output->x = (x + component);
    output->y = (y + (uint32)((sint32)(distance * pitch_s) / 4096));
    component = ((sint32)(distance * yaw_s) / 4096);
    component = ((sint32)(component * pitch_c) / 4096);
    output->z = (z + component);
    return distance;
}

static void camera_update_actor_samples(const ACTOR_IDENTITY *actor0, const ACTOR_IDENTITY *actor1, uint32 force)
{
    uint32 idx;
    uint32 x;
    uint32 second_x;
    uint32 z;
    uint32 second_z;
    FUNCTION_MARKER(0x8006465C, "SLUS_004.02");
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor1 = &actor_motion.playback[(uint32)(actor1 - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor0 = &actor_motion.playback[(uint32)(actor0 - actor_identity)];
    if ((sint16)motion_playback_actor0->mode || (sint16)motion_playback_actor1->mode)
        force = 1;
    for (idx = 0; idx < 2; ++idx)
    {
        const ACTOR_IDENTITY *actor = idx ? actor1 : actor0;
        CAMERA_ACTOR_SAMPLE *sample = &camera_state.actor_sample[idx];
        CAMERA_ACTOR_SAMPLE *prev = &camera_state.actor_sample[idx + 3];
        uint32 old_x = (sample->pos.x);
        uint32 old_y = (sample->pos.y);
        uint32 old_z = (sample->pos.z);
        uint32 old_key = (sample->side_key);
        prev->pos.x = (old_x);
        prev->pos.y = (old_y);
        prev->pos.z = (old_z);
        prev->side_key = (old_key);
        if ((sint16)camera_state.special_actor != (sint32)idx || (actor_motion.playback[(uint32)(actor - actor_identity)].frame & 1))
        {
            if (((animation_record_field(actor_motion_animation_view(&actor_motion.playback[(uint32)(actor - actor_identity)].animation), flags)) & 0x20000000) || (sint16)actor_motion.playback[(uint32)(actor - actor_identity)].mode || force)
            {
                sample->pos.x = (actor_pose_root[(uint32)(actor - actor_identity)].word[5]);
                sample->pos.z = (actor_pose_root[(uint32)(actor - actor_identity)].word[7]);
            }
            else
            {
                sample->pos.x = (actor_transform[(uint32)(actor - actor_identity)].pos[0]);
                sample->pos.z = (actor_transform[(uint32)(actor - actor_identity)].pos[2]);
            }
            sample->side_key = ((uint32)(sint16)actor_render_state.actor[(uint32)(actor - actor_identity)].scr.x);
            sample->pos.y = (actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[6] - 290);
            if ((sint16)actor_motion.control[(uint32)(actor - actor_identity)].action == 2 && (sint16)actor_identity[(uint32)(actor - actor_identity)].motion_character == 4)
                sample->pos.y = (sint32)0xFFFFF948;
        }
    }
    x = (camera_state.actor_sample[0].pos.x);
    second_x = (camera_state.actor_sample[1].pos.x);
    if (x != second_x)
        return;
    z = (camera_state.actor_sample[0].pos.z);
    second_z = (camera_state.actor_sample[1].pos.z);
    if (z != second_z)
        return;
    camera_state.actor_sample[0].pos.x = (x - 1);
    camera_state.actor_sample[0].pos.z = (z - 1);
    camera_state.actor_sample[1].pos.x = (x + 1);
    camera_state.actor_sample[1].pos.z = (z + 1);
    return;
}

static uint32 camera_actor_heading(const ACTOR_IDENTITY *actor0, const ACTOR_IDENTITY *actor1)
{
    const ACTOR_RENDER_ACTOR *render_actor0 = &actor_render_state.actor[(uint32)(actor0 - actor_identity)];
    const ACTOR_RENDER_ACTOR *render_actor1 = &actor_render_state.actor[(uint32)(actor1 - actor_identity)];
    uint32 target_x, ox, target_z, oz, angle;
    sint32 key0, key1;
    FUNCTION_MARKER(0x80066148, "SLUS_004.02");
    target_x = (camera_state.actor_sample[1].pos.x);
    ox = (camera_state.actor_sample[0].pos.x);
    key0 = (sint16)render_actor0->scr.x;
    target_z = (camera_state.actor_sample[1].pos.z);
    oz = (camera_state.actor_sample[0].pos.z);
    key1 = (sint16)render_actor1->scr.x;
    angle = geometry_dir_angle12(target_x - ox, target_z - oz);
    angle = (sint32)(sint16)angle;
    if (key0 >= key1)
        angle = (angle + 2048) & 0xFFF;
    return angle << 6;
}

static uint32 camera_choose_return_duration(void)
{
    uint32 camera, idx, val, x, own_x, z, own_z, angle, difference;
    CAMERA_VIEW snapshot;
    sint32 result, first_pos, second_pos;
    FUNCTION_MARKER(0x800679A4, "SLUS_004.02");
    camera = camera_state.track_key;
    if (camera < 30)
        idx = (uint32)(sint32)camera_track_kinds[camera] - 1;
    else
        idx = (sint32)camera < 0 && camera <= 0x87FFFFFF ? 0xFFFFFFFE : 0xFFFFFFFF;
    result = idx < 30 ? camera_action_profiles[idx].return_ticks : camera_return_prefix[idx + 2];
    if (result >= 2)
        return result;
    first_pos = (sint16)actor_render_state.actor[0].scr.x;
    second_pos = (sint16)actor_render_state.actor[1].scr.x;
    camera_copy_view(&snapshot, 1);
    if (snapshot.word[3] + 3639 >= 7279)
        return result;
    x = (camera_state.actor_sample[1].pos.x);
    own_x = (camera_state.actor_sample[0].pos.x);
    z = (camera_state.actor_sample[1].pos.z);
    own_z = (camera_state.actor_sample[0].pos.z);
    angle = geometry_dir_angle12(x - own_x, z - own_z);
    if (first_pos >= second_pos)
        angle = (angle + 2048) & 0xFFF;
    difference = snapshot.word[4] - (angle << 6);
    val = difference & 0x20000 ? difference | 0xFFFC0000 : difference & 0x3FFFF;
    return val + 3639 < 7279 ? 5 : (uint32)result;
}

static void camera_update_start_view(const ACTOR_IDENTITY *actor, uint32 reset)
{
    uint32 first_x;
    uint32 first_z;
    uint32 second_x;
    uint32 second_z;
    uint32 kind;
    uint32 frame;
    uint32 heading;
    uint32 height;
    uint32 lateral;
    uint32 idx;
    uint32 s;
    uint32 c;
    uint32 x;
    uint32 z;
    uint32 yaw;
    uint32 pitch;
    uint32 dot;

    FUNCTION_MARKER(0x80068D50, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    first_x = (camera_state.actor_sample[0].pos.x);
    first_z = (camera_state.actor_sample[0].pos.z);
    second_x = (camera_state.actor_sample[1].pos.x);
    second_z = (camera_state.actor_sample[1].pos.z);
    if ((sint32)reset < 0)
    {
        camera_state.start_mode = (~reset);
        heading = (sint16)transform_actor->angle[1];
        camera_state.start_tick = (0);
        camera_state.start_heading = (heading);
    }
    kind = camera_state.start_mode;
    if (!kind)
    {
        height = 0 - 1578;
        lateral = 0;
    }
    else
    {
        /* The initialized camera owner selects modes 0 and 1 */
        frame = camera_state.start_tick;
        idx = (camera_divide(frame << 11, 720) & 0xFFF) * 2;
        s = rsin((idx) >> 1);
        height = camera_divide(s * 100, 4096) - 1450;
        lateral = camera_divide(frame * 8000, 720) - 4000;
    }
    frame = camera_state.start_tick;
    camera_state.start_tick = (frame + 1);
    if (!motion_control_actor->frame_reset)
    {
        heading = 1024 - (uint32)((sint16)transform_actor->angle[1] / 16);
        camera_state.start_heading = (heading);
    }
    else
    {
        heading = (camera_state.start_heading);
    }
    idx = heading;
    if ((sint32)idx < 0)
        idx += 63;
    idx = (uint32)((sint32)idx >> 5) & 0x1FFE;
    c = rcos((idx) >> 1);
    s = rsin((idx) >> 1);
    x = first_x - camera_divide(4597 * c, 4096);
    z = first_z - camera_divide(4597 * s, 4096);
    x += camera_divide(lateral * s, 4096);
    z -= camera_divide(lateral * c, 4096);
    yaw = geometry_dir_angle12(camera_divide(second_x + first_x, 2) - x, camera_divide(second_z + first_z, 2) - z);
    yaw = ((uint32)(sint32)(sint16)yaw - 1024) << 6;
    idx = 0 - yaw;
    if ((sint32)idx < 0)
        idx += 63;
    idx = (uint32)((sint32)idx >> 5) & 0x1FFE;
    s = rsin((idx) >> 1);
    dot = s * (first_x - x);
    c = rcos((idx) >> 1);
    dot += c * (first_z - z);
    pitch = geometry_dir_angle12(camera_divide(dot, 4096), 0 - height);
    pitch = ((uint32)(sint32)(sint16)pitch << 6) - 6912;
    camera_write_view(x, height, z, pitch, yaw, 500, 0);
}

static void camera_refresh_anchor_cache(void)
{
    uint32 result, count, idx, cached_x;
    CAMERA_ANCHOR *anchor;
    CAMERA_ACTOR_SAMPLE *sample;
    sint32 signed_count, first_y, second_y;
    FUNCTION_MARKER(0x80069304, "SLUS_004.02");
    result = camera_find_special_track_actor();
    if ((sint32)result < 0)
    {
        camera_state.anchor_ticks = (uint16)0xFFFF;
    }
    else
    {
        signed_count = (sint16)camera_state.anchor_ticks;
        count = camera_state.anchor_ticks;
        camera_state.anchor_ticks = (uint16)(signed_count < 0 ? 0 : count + 1);
    }
    for (idx = 0; idx != 2; ++idx)
    {
        signed_count = (sint16)camera_state.anchor_ticks;
        count = camera_state.anchor_ticks;
        if (signed_count < 0 || !(count & 3))
        {
            anchor = &camera_state.anchor_cache[idx];
            sample = &camera_state.actor_sample[idx];
            anchor->x = (actor_pose_root[idx].word[5]);
            anchor->z = (actor_pose_root[idx].word[7]);
            first_y = actor_pose_hierarchy[idx].node[2].world.word[6];
            second_y = actor_pose_root[idx].word[6];
            if (second_y < first_y)
                first_y = second_y;
            cached_x = (anchor->x);
            anchor->y = (first_y);
            sample->pos.x = (cached_x);
            sample->pos.y = ((uint32)(anchor->y));
            sample->pos.z = ((uint32)(anchor->z));
        }
    }
}

static void camera_update_view_cycle(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 phase;
    uint32 timer;
    uint32 val;
    sint32 idx;
    sint32 remainder;

    FUNCTION_MARKER(0x80069100, "SLUS_004.02");
    camera_update_actor_samples(actor, opponent, 0);
    phase = camera_state.cycle_phase;
    switch (phase)
    {
        case 10:
            camera_update_ordinary(actor, opponent, 1, 5517);
            goto start_timer;
        case 11:
            camera_update_ordinary(actor, opponent, 0, 5517);
            break;
        case 20:
            camera_update_start_view(actor, 0xFFFFFFFF);
            goto start_timer;
        case 21:
        case 41:
            camera_update_start_view(actor, 0);
            break;
        case 30:
            camera_update_orbit(0xFFFFFFFF);
            goto start_timer;
        case 31:
            camera_update_orbit(0);
            break;
        case 40:
            camera_update_start_view(actor, 0xFFFFFFFE);
        start_timer:
            val = camera_state.cycle_phase;
            camera_state.cycle_ticks = (720);
            camera_state.cycle_phase = (uint16)(val + 1);
            break;
        default:
            idx = (sint16)camera_state.cycle_idx;
            remainder = idx % 4;
            camera_state.cycle_idx = (uint16)((uint32)remainder);
            val = camera_cycle_phases[remainder + 3];
            camera_state.cycle_phase = (uint16)val;
            camera_init_views(actor, opponent);
            break;
    }
    timer = camera_state.cycle_ticks - 1;
    camera_state.cycle_ticks = (timer);
    if ((sint32)timer < 0)
    {
        val = camera_state.cycle_idx + 1;
        idx = (sint16)val;
        camera_state.cycle_idx = (uint16)val;
        remainder = idx % 4;
        val = camera_cycle_phases[remainder + 3];
        camera_state.cycle_phase = (uint16)val;
    }
    camera_apply_view(0);
}

uint32 camera_update_approach_view(void)
{
    uint32 active, mode, distance, difference, scaled;
    sint32 offset, base_angle, angle, cur, target;
    FUNCTION_MARKER(0x80069414, "SLUS_004.02");
    active = camera_state.approach_enabled;
    if (!active)
        return active;
    camera_refresh_anchor_cache();
    mode = camera_state.approach_reset;
    distance = camera_state.approach_distance;
    offset = camera_state.approach_yaw_offset;
    base_angle = camera_state.approach_yaw;
    angle = camera_state.approach_pitch;
    camera_fit_view(angle, (uint32)offset + (uint32)base_angle, mode, distance, 1);
    cur = camera_state.approach_yaw_offset;
    target = camera_state.approach_yaw_target;
    difference = (uint32)target - (uint32)cur;
    camera_state.approach_reset = (uint8)0;
    if (difference & 0x20000)
        scaled = (difference | 0xFFFC0000) + 127;
    else
        scaled = difference & 0x3FFFF;
    camera_state.approach_yaw_offset = (sint16)((uint32)cur + (uint32)((sint32)scaled >> 7));
    distance = camera_state.approach_distance;
    scaled = (4413 - distance) * 6;
    if ((sint32)scaled < 0)
        scaled += 255;
    camera_state.approach_distance = (distance + (uint32)((sint32)scaled >> 8));
    camera_apply_view(1);
    camera_state.enabled = (uint16)0;
    return 0x800B0000;
}

static uint32 camera_random_scaled(uint32 limit)
{
    uint32 random;
    uint32 sequence;
    uint32 product;
    FUNCTION_MARKER(0x800566E8, "SLUS_004.02");
    random = randPSX();
    sequence = ai_random_seed;
    product = limit * ((random + sequence) & 0x7FFF);
    ai_random_seed = sequence * 5 + 3;
    return ((sint32)product / 32768);
}

uint32 camera_init_approach_view(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second)
{
    uint32 flag;
    uint32 second_x;
    uint32 first_x;
    uint32 second_z;
    uint32 first_z;
    uint32 angle;
    uint32 random;
    uint32 product;
    uint32 pitch;
    uint32 yaw;
    FUNCTION_MARKER(0x8006953C, "SLUS_004.02");
    camera_reset();
    camera_init_views(first, second);
    camera_state.anchor_ticks = (uint16)0xFFFF;
    camera_state.approach_enabled = (uint8)1;
    camera_state.blend_weight[0] = (uint16)0;
    camera_state.blend_weight[1] = (uint16)4096;
    camera_state.blend_weight[2] = (uint16)0;
    flag = camera_state.approach_side;
    camera_state.approach_reset = (uint8)1;
    camera_state.approach_distance = (11034);
    camera_state.approach_pitch = (sint16)0;
    second_x = (camera_state.actor_sample[1].pos.x);
    first_x = (camera_state.actor_sample[0].pos.x);
    second_z = (camera_state.actor_sample[1].pos.z);
    first_z = (camera_state.actor_sample[0].pos.z);
    camera_state.approach_side = ((uint8)((flag + 1) & 1));
    angle = geometry_dir_angle12(second_x - first_x, second_z - first_z);
    camera_state.approach_yaw = ((uint16)((uint32)(sint32)(sint16)angle << 6));
    random = randPSX();
    if (random & 1)
        (void)(uint16)camera_state.approach_yaw;
    if (!camera_state.approach_side)
    {
        random = camera_random_scaled(0xE38E);
        angle = (uint16)camera_state.approach_yaw;
        camera_state.approach_yaw = ((uint16)(angle - 29127 + random));
        random = camera_random_scaled(30);
        product = (random + 25) << 18;
        pitch = ((sint32)product / 360);
        camera_state.approach_yaw_offset = ((uint16)pitch);
        random = camera_random_scaled(30);
        product = (random + 25) << 18;
        yaw = 0 - (uint32)((sint32)product / 360);
        camera_state.approach_yaw_target = ((uint16)yaw);
        if (randPSX() & 1)
        {
            pitch = (uint16)camera_state.approach_yaw_offset;
            yaw = (uint16)camera_state.approach_yaw_target;
            camera_state.approach_yaw_offset = ((uint16)(0 - pitch));
            camera_state.approach_yaw_target = ((uint16)(0 - yaw));
        }
    }
    else
    {
        random = camera_random_scaled(0x15555);
        angle = (uint16)camera_state.approach_yaw;
        camera_state.approach_yaw_target = (sint16)0;
        camera_state.approach_yaw_offset = (sint16)0;
        camera_state.approach_yaw = ((uint16)(angle + 21846 + random));
    }
    return camera_update_approach_view();
}

void camera_disable_approach_view(void)
{
    FUNCTION_MARKER(0x80069708, "SLUS_004.02");
    camera_state.approach_enabled = (uint8)0;
    return;
}

uint32 camera_build_matrix(const CAMERA_POSE *transform, MATRIX *matrix)
{
    MATRIX rotation = {0};
    uint32 idx;
    uint32 s;
    uint32 c;
    sint32 first;
    sint32 second;
    sint32 third;
    uint32 x;
    uint32 y;
    uint32 z;
    FUNCTION_MARKER(0x80045CA8, "SLUS_004.02");
    idx = ((0 - (uint32)transform->data.roll) & 0xFFF) * 2;
    s = (uint16)rsin(idx >> 1);
    c = (uint16)rcos(idx >> 1);
    rotation.m[0][0] = (sint16)c;
    rotation.m[0][1] = (sint16)(0 - s);
    rotation.m[1][0] = (sint16)s;
    rotation.m[1][1] = (sint16)c;
    rotation.m[2][2] = 4096;
    idx = ((0 - (uint32)transform->data.yaw) & 0xFFF) * 2;
    s = (uint16)rsin(idx >> 1);
    c = (uint16)rcos(idx >> 1);
    matrix->m[0][1] = (sint16)0;
    matrix->m[1][0] = (sint16)0;
    matrix->m[1][1] = (sint16)4096;
    matrix->m[1][2] = (sint16)0;
    matrix->m[2][1] = (sint16)0;
    matrix->m[0][0] = ((uint16)c);
    matrix->m[0][2] = ((uint16)(0 - s));
    matrix->m[2][0] = ((uint16)s);
    matrix->m[2][2] = ((uint16)c);
    MulMatrix0(matrix, &rotation, matrix);
    idx = ((0 - (uint32)transform->data.pitch) & 0xFFF) * 2;
    s = (uint16)rsin(idx >> 1);
    c = (uint16)rcos(idx >> 1);
    rotation.m[0][0] = 4096;
    rotation.m[0][1] = 0;
    rotation.m[0][2] = 0;
    rotation.m[1][0] = 0;
    rotation.m[2][0] = 0;
    rotation.m[1][1] = (sint16)c;
    rotation.m[1][2] = (sint16)s;
    rotation.m[2][1] = (sint16)(0 - s);
    rotation.m[2][2] = (sint16)c;
    MulMatrix0(&rotation, matrix, matrix);
    first = matrix->m[1][0];
    second = matrix->m[1][1];
    matrix->m[1][0] = ((uint16)((first * 7122) / 4096));
    third = matrix->m[1][2];
    matrix->m[1][1] = ((uint16)((second * 7122) / 4096));
    matrix->m[1][2] = ((uint16)((third * 7122) / 4096));
    matrix->t[2] = 0;
    matrix->t[1] = 0;
    matrix->t[0] = 0;
    x = (transform->data.pos.x);
    y = (transform->data.pos.y);
    z = (transform->data.pos.z);
    return matrix_apply_long_software(matrix, 0 - x, 0 - y, 0 - z, (uint32 *)&matrix->t[0], (uint32 *)&matrix->t[1], (uint32 *)&matrix->t[2]);
}

static uint32 camera_publish_fixed_transform(const CAMERA_TRANSFORM *transform)
{
    uint32 first, second, third;
    sint32 x, y, z;
    FUNCTION_MARKER(0x8004610C, "SLUS_004.02");
    first = transform->data.pitch;
    second = transform->data.yaw;
    third = transform->data.roll;
    camera_state.transform.data.pitch = first;
    camera_state.transform.data.yaw = second;
    camera_state.transform.data.roll = third;
    first = transform->data.pos.x;
    second = transform->data.pos.y;
    third = transform->data.pos.z;
    camera_state.transform.data.pos.x = first;
    camera_state.transform.data.pos.y = second;
    camera_state.transform.data.pos.z = third;
    x = camera_state.transform.data.pitch;
    y = camera_state.transform.data.yaw;
    camera_state.transform.data.pitch = (x / 64);
    z = camera_state.transform.data.roll;
    camera_state.transform.data.yaw = (y / 64);
    camera_state.transform.data.roll = (z / 64);
    return camera_build_matrix(&camera_state.transform, &camera_state.matrix.data);
}

uint32 camera_publish_transform(const CAMERA_TRANSFORM *transform)
{
    uint32 first, second, third;

    FUNCTION_MARKER(0x800461C0, "SLUS_004.02");
    first = transform->data.pitch;
    second = transform->data.yaw;
    third = transform->data.roll;
    camera_state.transform.data.pitch = first;
    camera_state.transform.data.yaw = second;
    camera_state.transform.data.roll = third;
    first = transform->data.pos.x;
    second = transform->data.pos.y;
    third = transform->data.pos.z;
    camera_state.transform.data.pos.x = first;
    camera_state.transform.data.pos.y = second;
    camera_state.transform.data.pos.z = third;
    return camera_build_matrix(&camera_state.transform, &camera_state.matrix.data);
}

static void camera_build_focus_transform(const CAMERA_FOCUS *focus, CAMERA_TRANSFORM *output)
{
    uint32 dx, dy, dz, val, other, root, angle;
    FUNCTION_MARKER(0x80045EE8, "SLUS_004.02");
    val = (focus->target.x);
    other = (focus->eye.x);
    dx = val - other;
    val = (focus->target.z);
    other = (focus->eye.z);
    dz = val - other;
    val = (focus->target.y);
    other = (focus->eye.y);
    dy = val - other;
    root = geometry_integer_sqrt(dx * dx + dz * dz);
    angle = (sint16)geometry_dir_angle12(root, dy);
    output->data.pitch = (angle);
    val = angle & 0xFFF;
    if (angle & 0x800)
        val -= 4096;
    output->data.pitch = (val);
    angle = (uint32)(sint16)geometry_dir_angle12(dx, dz) - 1024;
    output->data.yaw = (angle);
    output->data.roll = ((uint32)(focus->roll));
    output->data.pos.x = ((uint32)(focus->eye.x));
    output->data.pos.y = ((uint32)(focus->eye.y));
    val = (focus->eye.z);
    output->data.pos.z = (val);
    return;
}

void camera_init_finish_view(const ACTOR_IDENTITY *actor, uint32 health)
{
    uint32 seed, idx, val, x;
    sint32 heading, s, c, kind, scale;
    FUNCTION_MARKER(0x8006875C, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    const ACTOR_IDENTITY *identity_actor = actor;
    camera_state.blend_weight[0] = (uint16)4096;
    camera_state.blend_weight[1] = (uint16)0;
    camera_state.blend_weight[2] = (uint16)0;
    if (!health)
    {
        camera_state.finish_height_offset = (0);
        val = ((uint32)randPSX() & 127) - 64;
        camera_state.finish_yaw_jitter = (val);
        return;
    }
    seed = simulation_random_seed;
    heading = (sint16)transform_actor->facing[0].heading;
    seed = (seed + 1) * 69069;
    simulation_random_seed = seed;
    idx = ((((seed >> 16) * 1025) >> 16) + 512 - (uint32)(heading / 16)) & 0xFFF;
    idx *= 2;
    s = rsin(idx >> 1);
    kind = (sint16)identity_actor->motion_character;
    c = rcos(idx >> 1);
    scale = kind == 11 ? 6596 : 3978;
    val = actor_pose_root[(uint32)(actor - actor_identity)].word[5] + c * scale / 4096;
    camera_state.finish_focus.eye.x = (val);
    val = actor_pose_root[(uint32)(actor - actor_identity)].word[7] + s * scale / 4096;
    camera_state.finish_focus.eye.z = (val);
    camera_state.finish_focus.eye.y = (sint32)((uint32)-1500);
    x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
    camera_state.finish_focus.target.y = (sint32)((uint32)-1425);
    camera_state.finish_focus.target.x = (x);
    val = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
    camera_state.finish_focus.roll = (0);
    camera_state.finish_focus.reset_word = (0);
    camera_state.finish_focus.target.z = (val);
    camera_render.eye = (VECTORF){(float)camera_state.finish_focus.eye.x, (float)camera_state.finish_focus.eye.y, (float)camera_state.finish_focus.eye.z};
    camera_render.target = (VECTORF){(float)camera_state.finish_focus.target.x, (float)camera_state.finish_focus.target.y, (float)camera_state.finish_focus.target.z};
    return;
}

static uint32 camera_update_finish_view(const ACTOR_IDENTITY *actor, uint32 defeated)
{
    CAMERA_TRANSFORM transform;
    uint32 first;
    uint32 second;
    uint32 dx;
    uint32 dz;
    uint32 distance;
    uint32 threshold;
    uint32 height;
    uint32 correction;
    uint32 y;
    sint32 character;

    FUNCTION_MARKER(0x8006895C, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    const ACTOR_IDENTITY *identity_actor = actor;
    camera_state.enabled = (uint16)0;
    if (!(defeated & 1))
    {
        camera_render_finish_step(actor);
        first = (camera_state.finish_focus.target.x);
        second = (camera_state.finish_focus.eye.x);
        dx = first - second;
        first = (camera_state.finish_focus.target.z);
        second = (camera_state.finish_focus.eye.z);
        dz = first - second;
        distance = geometry_gte_sq_root(dx * dx + dz * dz);
        character = (sint16)identity_actor->motion_character;
        height = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[6];
        threshold = distance - (character == 11 ? 6282 : 3664);
        if ((sint32)threshold > 0)
        {
            dx = ((sint64)(sint32)(dx << 1) / (sint32)distance);
            dz = ((sint64)(sint32)(dz << 1) / (sint32)distance);
            first = (camera_state.finish_focus.eye.x);
            second = (camera_state.finish_focus.eye.z);
            camera_state.finish_focus.eye.x = (first + dx);
            camera_state.finish_focus.eye.z = (second + dz);
        }
        first = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
        second = (camera_state.finish_focus.target.x);
        correction = (first - second) * 6;
        if ((sint32)correction < 0)
            correction += 127;
        y = (camera_state.finish_focus.target.y);
        camera_state.finish_focus.target.x = (second + (uint32)((sint32)correction >> 7));
        correction = (height - y) * 6;
        if ((sint32)correction < 0)
            correction += 127;
        y += (uint32)((sint32)correction >> 7);
        camera_state.finish_focus.target.y = (y);
        first = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
        second = (camera_state.finish_focus.target.z);
        correction = (first - second) * 6;
        if ((sint32)correction < 0)
            correction += 127;
        camera_state.finish_focus.target.z = (second + (uint32)((sint32)correction >> 7));
        if ((sint16)camera_state.track_policy == 2)
        {
            first = (camera_state.finish_focus.eye.y);
            if ((sint32)(first - y) < -400)
                camera_state.finish_focus.target.y = (first + 400);
        }
        camera_build_focus_transform(&camera_state.finish_focus, &transform);
    }
    else
    {
        if (match_control.session.mode != 7)
            camera_state.finish_transform_active = 1;
        first = ((sint16)transform_actor->facing[0].heading / 16);
        transform.data.pitch = (1024);
        second = (camera_state.finish_yaw_jitter);
        transform.data.roll = (0);
        transform.data.yaw = ((3072 - first) + (second - 1024));
        second = (camera_state.finish_height_offset);
        first = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
        transform.data.pos.y = ((uint32)-7853 - second);
        transform.data.pos.x = (first);
        transform.data.pos.z = (actor_pose_root[(uint32)(actor - actor_identity)].word[7]);
    }
    camera_state.transform.data.pitch = transform.data.pitch;
    camera_state.transform.data.yaw = transform.data.yaw;
    camera_state.transform.data.roll = transform.data.roll;
    camera_state.transform.data.pos.x = transform.data.pos.x;
    camera_state.transform.data.pos.y = transform.data.pos.y;
    camera_state.transform.data.pos.z = transform.data.pos.z;
    return camera_build_matrix(&camera_state.transform, &camera_state.matrix.data);
}

void camera_init_stage_shear(uint32 idx)
{
    uint32 yaw, pitch, numerator_x, numerator_z, quotient_x, quotient_z;
    sint32 denominator;
    SVECTOR vector = {0};
    MATRIX matrix = {0};
    VECTOR t;
    FUNCTION_MARKER(0x80035F2C, "SLUS_004.02");
    actor_render_get_stage_shear(idx, &yaw, &pitch);
    hd_set_shadow_light(yaw, pitch, actor_render_stage_auxiliary_color(idx));
    vector.vx = 0;
    vector.vy = (sint16)(0 - (yaw & 0xFFFF));
    vector.vz = (sint16)(0 - (pitch & 0xFFFF));
    actor_pose_build_scene_rotation(&vector, &matrix);
    vector.vx = 4096;
    vector.vy = 0;
    vector.vz = 0;
    ApplyMatrix(&matrix, &vector, &t);
    numerator_x = (uint32)t.vx << 12;
    denominator = t.vy;
    quotient_x = denominator ? (uint32)((sint64)(sint32)numerator_x / denominator) : ((sint32)numerator_x < 0 ? 1 : 0xFFFFFFFF);
    numerator_z = (uint32)t.vz << 12;
    quotient_z = denominator ? (uint32)((sint64)(sint32)numerator_z / denominator) : ((sint32)numerator_z < 0 ? 1 : 0xFFFFFFFF);
    camera_state.stage_shear.data.m[0][0] = (sint16)(ONE);
    camera_state.stage_shear.data.m[0][2] = (sint16)0;
    camera_state.stage_shear.data.m[1][0] = (sint16)0;
    camera_state.stage_shear.data.m[1][1] = (sint16)0;
    camera_state.stage_shear.data.m[1][2] = (sint16)0;
    camera_state.stage_shear.data.m[2][0] = (sint16)0;
    camera_state.stage_shear.data.m[2][2] = (sint16)(ONE);
    camera_state.stage_shear.data.m[0][1] = (sint16)(0 - quotient_x);
    camera_state.stage_shear.data.m[2][1] = (sint16)(0 - quotient_z);
    return;
}

uint32 camera_publish_render_matrices(void)
{
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 result;
    uint32 offset;
    FUNCTION_MARKER(0x80036000, "SLUS_004.02");
    if (!camera_state.finish_transform_active)
    {
        for (offset = 0; offset < 32; offset += 8)
        {
            first = camera_state.matrix.word[offset / 4];
            second = camera_state.matrix.word[offset / 4 + 1];
            camera_state.render_matrix[0].word[offset / 4] = first;
            camera_state.render_matrix[0].word[offset / 4 + 1] = second;
        }
        MulMatrix0(&camera_state.matrix.data, &camera_state.stage_shear.data, &camera_state.render_matrix[1].data);
        result = (camera_state.matrix.data.t[0]);
        second = (camera_state.matrix.data.t[1]);
        third = (camera_state.matrix.data.t[2]);
        camera_state.render_matrix[1].data.t[0] = (result);
        camera_state.render_matrix[1].data.t[1] = (second);
        camera_state.render_matrix[1].data.t[2] = (third);
    }
    else
    {
        first = (camera_state.matrix.data.t[0]);
        second = (camera_state.matrix.data.t[1]);
        third = (camera_state.matrix.data.t[2]);
        camera_state.render_matrix[0].data.m[0][0] = (sint16)(ONE);
        camera_state.render_matrix[0].data.m[0][1] = (sint16)0;
        camera_state.render_matrix[0].data.m[0][2] = (sint16)0;
        camera_state.render_matrix[0].data.m[1][0] = (sint16)0;
        camera_state.render_matrix[0].data.m[1][1] = (sint16)(ONE);
        camera_state.render_matrix[0].data.m[1][2] = (sint16)0;
        camera_state.render_matrix[0].data.m[2][0] = (sint16)0;
        camera_state.render_matrix[0].data.m[2][1] = (sint16)0;
        camera_state.render_matrix[0].data.m[2][2] = (sint16)(ONE);
        camera_state.render_matrix[0].data.t[0] = (first);
        camera_state.render_matrix[0].data.t[1] = (second);
        camera_state.render_matrix[0].data.t[2] = (third - 2618);
        MulMatrix0(&camera_state.matrix.data, &camera_state.render_matrix[0].data, &camera_state.render_matrix[0].data);
        MulMatrix0(&camera_state.render_matrix[0].data, &camera_state.stage_shear.data, &camera_state.render_matrix[1].data);
        first = (camera_state.matrix.data.t[0]);
        result = (camera_state.matrix.data.t[2]);
        second = (camera_state.matrix.data.t[1]);
        result -= 1868;
        camera_state.render_matrix[1].data.t[0] = (first);
        camera_state.render_matrix[1].data.t[1] = (second);
        camera_state.render_matrix[1].data.t[2] = (result);
    }
    return result;
}

static uint32 camera_begin_result_view(const ACTOR_IDENTITY *actor)
{
    uint32 toggle;
    FUNCTION_MARKER(0x800686B0, "SLUS_004.02");
    toggle = camera_state.result_view_variant;
    camera_state.enabled = (uint16)0;
    camera_state.result_actor = actor;
    toggle = (toggle + 1) & 1;
    camera_state.result_view_variant = (uint16)toggle;
    uint32 result = toggle ? camera_init_result_drift(actor) : camera_init_result_follow(actor);

    camera_render_result_begin(actor);
    return result;
}

static uint32 camera_update_result_view(void)
{
    sint32 toggle;
    const ACTOR_IDENTITY *actor;
    FUNCTION_MARKER(0x8006870C, "SLUS_004.02");
    toggle = (sint16)camera_state.result_view_variant;
    camera_state.enabled = (uint16)0;
    actor = camera_state.result_actor;
    camera_render_result_step(actor);
    return toggle ? camera_update_result_drift(actor) : camera_update_result_follow(actor);
}

static uint32 camera_build_aim_transform(const uint32 *input, uint32 *output)
{
    uint32 dx, dy, dz, val, root, angle, cached_roll, pos_z;
    FUNCTION_MARKER(0x80045FEC, "SLUS_004.02");
    dx = input[3] - input[0];
    dz = input[5] - input[2];
    dy = input[4] - input[1];
    root = geometry_integer_sqrt(dx * dx + dz * dz);
    angle = (sint16)geometry_dir_angle12(root, dy);
    output[0] = angle;
    val = angle & 0xFFF;
    if (angle & 0x800)
        val -= 4096;
    output[0] = val;
    output[1] = (uint32)(sint16)geometry_dir_angle12(dx, dz) - 1024;
    output[2] = input[6];
    val = input[0];
    cached_roll = output[2];
    output[5] = val;
    output[6] = input[1];
    val = output[0];
    pos_z = input[2];
    output[0] = val << 6;
    val = output[1];
    output[2] = cached_roll << 6;
    output[7] = pos_z;
    val <<= 6;
    output[1] = val;
    return val;
}

static uint32 camera_aim_actor(const ACTOR_IDENTITY *actor, const CAMERA_ANCHOR *pos, CAMERA_TRANSFORM *view)
{
    uint32 input[7], output[8], val, bound, x, z, ox, oz, dx, dz, sq, idx;
    sint32 angle, s, c;
    FUNCTION_MARKER(0x80046270, "SLUS_004.02");
    view->word[5] = (pos->x);
    view->word[6] = (pos->y);
    view->word[7] = (pos->z);
    input[6] = 0;
    input[0] = view->word[5];
    input[1] = view->word[6];
    input[2] = view->word[7];
    input[3] = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
    input[4] = actor_pose_root[(uint32)(actor - actor_identity)].word[6];
    input[5] = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
    camera_build_aim_transform(input, view->word);
    input[4] = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[6] - 290;
    camera_build_aim_transform(input, output);
    bound = output[0] + 4004;
    val = view->word[0];
    if ((sint32)bound < (sint32)val)
        val = bound;
    view->word[0] = val;
    input[4] = 0;
    camera_build_aim_transform(input, output);
    bound = output[0] - 6917;
    val = view->word[0];
    if ((sint32)bound < (sint32)val)
        val = bound;
    view->word[0] = val;
    if ((sint16)camera_state.track_policy && (sint32)val < 0)
        view->word[0] = 0;
    x = view->word[5];
    ox = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
    dx = x - ox;
    oz = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
    z = view->word[7];
    dz = z - oz;
    sq = dx * dx + dz * dz;
    if ((sint32)sq >= 33640000)
        return 0;
    angle = view->word[1];
    val = angle;
    if (angle < 0)
        val += 63;
    idx = ((sint32)val >> 5) & 0x1FFE;
    s = rsin(idx >> 1) * 5800;
    x = ox + s / 4096;
    c = rcos(idx >> 1) * 5800;
    z = oz - c / 4096;
    view->word[5] = x;
    view->word[7] = z;
    return z;
}

static uint32 camera_init_result_follow(const ACTOR_IDENTITY *actor)
{
    uint32 seed, idx, val, z;
    sint32 heading, c, s, mode;
    CAMERA_ANCHOR pos;
    FUNCTION_MARKER(0x80046460, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    seed = simulation_random_seed;
    heading = (sint16)transform_actor->angle[1];
    seed = (seed + 1) * 69069;
    simulation_random_seed = seed;
    idx = ((((seed >> 16) * 683) >> 16) + 683 - (uint32)(heading / 16)) & 0xFFF;
    idx *= 2;
    c = rcos(idx >> 1) * 3953;
    s = rsin(idx >> 1) * 3953;
    val = actor_pose_root[(uint32)(actor - actor_identity)].word[5] + c / 4096;
    camera_state.result_view[0].transform.data.pos.x = (val);
    pos.x = (val);
    z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
    mode = (sint16)camera_state.track_policy;
    val = z + s / 4096;
    camera_state.result_view[0].transform.data.pos.z = (val);
    pos.z = (val);
    val = mode ? actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[6] - 290 : (uint32)-850;
    camera_state.result_view[0].transform.data.pos.y = (val);
    pos.y = (val);
    return camera_aim_actor(actor, &pos, &camera_state.result_view[0].transform);
}

static uint32 camera_update_result_drift(const ACTOR_IDENTITY *actor)
{
    uint32 x, z, dx, dy, dz, sq_x, sq_z, distance, amount, divisor, product, step_x, step_z;
    uint32 old, delta, val, idx, y;
    sint32 velocity_x, velocity_z, bound;
    CAMERA_ANCHOR pos;
    CAMERA_TRANSFORM view;
    FUNCTION_MARKER(0x80046A20, "SLUS_004.02");
    velocity_x = camera_state.result_drift_vel[0];
    x = (camera_state.result_view[1].transform.data.pos.x);
    velocity_z = camera_state.result_drift_vel[1];
    z = (camera_state.result_view[1].transform.data.pos.z);
    x += velocity_x;
    z += velocity_z;
    camera_state.result_view[1].transform.data.pos.x = (x);
    camera_state.result_view[1].transform.data.pos.z = (z);
    dx = actor_pose_root[(uint32)(actor - actor_identity)].word[5] - x;
    dy = actor_pose_root[(uint32)(actor - actor_identity)].word[6];
    dy -= (uint32)camera_state.result_view[1].transform.data.pos.y;
    sq_x = dx * dx;
    dz = actor_pose_root[(uint32)(actor - actor_identity)].word[7] - z;
    sq_z = dz * dz;
    distance = geometry_gte_sq_root(sq_x + dy * dy + sq_z);
    amount = 2308 - distance;
    if ((sint32)amount > 0)
    {
        divisor = geometry_gte_sq_root(sq_x + sq_z);
        product = amount * dx;
        step_x = divisor ? (uint32)((sint64)(sint32)product / (sint32)divisor) : ((sint32)product < 0 ? 1 : 0xFFFFFFFF);
        product = amount * dz;
        step_z = divisor ? (uint32)((sint64)(sint32)product / (sint32)divisor) : ((sint32)product < 0 ? 1 : 0xFFFFFFFF);
        x = (camera_state.result_view[1].transform.data.pos.x);
        camera_state.result_view[1].transform.data.pos.x = (x - (uint32)((sint32)step_x / 16));
        z = (camera_state.result_view[1].transform.data.pos.z);
        camera_state.result_view[1].transform.data.pos.z = (z - (uint32)((sint32)step_z / 16));
    }
    pos.x = ((uint32)(camera_state.result_view[1].transform.data.pos.x));
    pos.y = ((uint32)(camera_state.result_view[1].transform.data.pos.y));
    pos.z = ((uint32)(camera_state.result_view[1].transform.data.pos.z));
    camera_aim_actor(actor, &pos, &view);
    old = (camera_state.result_view[1].transform.data.pitch);
    delta = view.word[0] - old;
    val = (delta & 0x20000) ? (delta | 0xFFFC0000) + 31 : delta & 0x3FFFF;
    x = old + ((sint32)val >> 5);
    old = (camera_state.result_view[1].transform.data.yaw);
    camera_state.result_view[1].transform.data.pitch = (x);
    delta = view.word[1] - old;
    val = (delta & 0x20000) ? (delta | 0xFFFC0000) + 15 : delta & 0x3FFFF;
    camera_state.result_view[1].transform.data.yaw = (old + ((sint32)val >> 4));
    val = (camera_state.result_view[1].transform.data.pitch);
    if ((sint32)val > 0)
    {
        idx = ((sint32)val >> 5) & 0x1FFE;
        bound = -7500 * rsin(idx >> 1) / 4096;
        y = (camera_state.result_view[1].transform.data.pos.y);
        if (bound < (sint32)y)
            camera_state.result_view[1].transform.data.pos.y = (y + (uint32)((sint32)((uint32)bound - y) / 16));
    }
    return camera_publish_fixed_transform(&camera_state.result_view[1].transform);
}

static const sint16 camera_result_drift_longitudinal[3] = {4500, 5000, 5500};
static const sint16 camera_result_drift_lateral[3] = {1800, 2000, 2200};
static const sint16 camera_result_drift_height[3] = {-950, -1100, -1650};

static uint32 camera_init_result_drift(const ACTOR_IDENTITY *actor)
{
    uint32 seed, first_idx, second_idx, idx, dx, dz, side_x, side_z, x;
    sint32 longitudinal, lateral, height, heading, s, c;
    CAMERA_ANCHOR pos;
    FUNCTION_MARKER(0x800467A0, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    seed = (simulation_random_seed + 1) * 69069;
    first_idx = ((seed >> 16) * 3) >> 16;
    simulation_random_seed = seed;
    seed = (seed + 1) * 69069;
    second_idx = ((seed >> 16) * 3) >> 16;
    longitudinal = camera_result_drift_longitudinal[first_idx];
    simulation_random_seed = seed;
    lateral = camera_result_drift_lateral[second_idx];
    seed = (seed + 1) * 69069;
    idx = ((seed >> 16) * 3) >> 16;
    simulation_random_seed = seed;
    height = camera_result_drift_height[idx];
    if (height < -1949)
        lateral = 2200;
    heading = (sint16)transform_actor->angle[1];
    idx = (1024 - (uint32)(heading / 16)) & 0xFFF;
    c = rcos(idx);
    s = rsin(idx);
    camera_state.result_drift_vel[0] = (sint16)(-c / 512);
    side_x = (uint32)lateral * (uint32)s;
    side_z = (uint32)lateral * (uint32)-c;
    dx = (uint32)longitudinal * (uint32)c;
    camera_state.result_drift_vel[1] = (sint16)(-s / 512);
    dz = (uint32)longitudinal * (uint32)s;
    seed = (seed + 1) * 69069;
    simulation_random_seed = seed;
    if ((seed >> 16) <= 0x7FFF)
    {
        side_x = 0 - side_x;
        side_z = 0 - side_z;
    }
    dx += side_x;
    dz += side_z;
    x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
    camera_state.result_view[1].transform.data.pos.y = (height);
    pos.y = (height);
    x += (sint32)dx / 4096;
    camera_state.result_view[1].transform.data.pos.x = (x);
    pos.x = (x);
    pos.z = (actor_pose_root[(uint32)(actor - actor_identity)].word[7] + (sint32)dz / 4096);
    camera_state.result_view[1].transform.data.pos.z = ((uint32)(pos.z));
    return camera_aim_actor(actor, &pos, &camera_state.result_view[1].transform);
}

static uint32 camera_update_result_follow(const ACTOR_IDENTITY *actor)
{
    uint32 dx, dy, dz, origin, len, step_x, step_y, step_z, val, y, z, difference, change, heading;
    CAMERA_ANCHOR pos;
    CAMERA_TRANSFORM view;
    FUNCTION_MARKER(0x800465BC, "SLUS_004.02");
    val = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
    origin = (camera_state.result_view[0].transform.data.pos.x);
    dx = val - origin;
    val = actor_pose_root[(uint32)(actor - actor_identity)].word[6];
    origin = (camera_state.result_view[0].transform.data.pos.y);
    dy = val - origin;
    val = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
    origin = (camera_state.result_view[0].transform.data.pos.z);
    dz = val - origin;
    len = geometry_gte_sq_root(dx * dx + dy * dy + dz * dz);
    if ((sint32)(len - 2513) > 0)
    {
        step_x = ((sint64)(sint32)(dx << 3) / (sint32)len);
        step_y = ((sint64)(sint32)(dy << 3) / (sint32)len);
        step_z = ((sint64)(sint32)(dz << 3) / (sint32)len);
        val = (camera_state.result_view[0].transform.data.pos.x);
        camera_state.result_view[0].transform.data.pos.x = (val + step_x);
        y = (camera_state.result_view[0].transform.data.pos.y);
        z = (camera_state.result_view[0].transform.data.pos.z);
        camera_state.result_view[0].transform.data.pos.y = (y + step_y);
        camera_state.result_view[0].transform.data.pos.z = (z + step_z);
    }
    pos.x = ((uint32)(camera_state.result_view[0].transform.data.pos.x));
    pos.y = ((uint32)(camera_state.result_view[0].transform.data.pos.y));
    pos.z = ((uint32)(camera_state.result_view[0].transform.data.pos.z));
    camera_aim_actor(actor, &pos, &view);
    val = (camera_state.result_view[0].transform.data.pitch);
    difference = view.word[0] - val;
    change = difference & 0x20000 ? (difference | 0xFFFC0000) + 31 : difference & 0x3FFFF;
    val += (uint32)((sint32)change >> 5);
    heading = (camera_state.result_view[0].transform.data.yaw);
    camera_state.result_view[0].transform.data.pitch = (val);
    difference = view.word[1] - heading;
    change = difference & 0x20000 ? (difference | 0xFFFC0000) + 31 : difference & 0x3FFFF;
    camera_state.result_view[0].transform.data.yaw = (heading + (uint32)((sint32)change >> 5));
    return camera_publish_fixed_transform(&camera_state.result_view[0].transform);
}

static const sint8 shake_samples_0[] = {
    1,
    2,
    1,
    0,
    -1,
    0,
    -128,
};

static const sint8 shake_samples_1[] = {
    3, 2, 0, -2, -3, 0, 3, 2, 0, -3, -2, 0, 2, 1, 0, -2, -1, 0, 1, 0, 0, -1, 0, 0, -128,
};

static const sint8 shake_samples_2[] = {
    4, 3, 0, -4, -3, 0, 4, 3, 0, -4, -3, 0, 3, 2, 0, -3, -2, 0, 3, 2, 0, -3, -2, 0, 3, 2, 0, -3, -2, 0, 2, 1, 0, -2, -1, 0, 2, 1, 0, -2, -1, 0, 2, 1, 0, -2, -1, 0, 2, 1, 0, -2, -1, 0, 1, 0, 0, -1, 0, 0, 1, 0, 0, -1, 0, 0, 1, 0, 0, -1, 0, 0, 1, 0, 0, -1, 0, 0, 1, 0, 0, -1, 0, 0, -128,
};

static const sint8 *const shake_patterns[] = {shake_samples_0, shake_samples_1, shake_samples_2};

void camera_stop_shake(void)
{
    FUNCTION_MARKER(0x8004ACF0, "SLUS_004.02");
    camera_state.shake_sample = NULL;
    return;
}

uint32 camera_start_shake(uint32 idx)
{
    FUNCTION_MARKER(0x8004ACFC, "SLUS_004.02");
    camera_state.shake_sample = shake_patterns[idx];
    return pad_queue_shake_rumble(idx);
}

void camera_update_shake(void)
{
    const sint8 *stream;
    sint32 delta;
    FUNCTION_MARKER(0x8004AD34, "SLUS_004.02");
    stream = camera_state.shake_sample;
    if (!stream)
        return;
    delta = *stream;
    camera_state.shake_sample = stream + 1;
    if (delta == -128)
    {
        camera_state.shake_sample = NULL;
        delta = 0;
    }
    camera_state.transform.data.pitch = ((uint32)(camera_state.transform.data.pitch) + (uint32)delta);
    return;
}

uint32 camera_prepare_hit_weights(void)
{
    uint32 grp;
    FUNCTION_MARKER(0x80067BE4, "SLUS_004.02");
    if (camera_hit_weights.ready)
        return 0x80020000;
    for (grp = 0; grp < CAMERA_HIT_GROUP_COUNT; ++grp)
    {
        uint32 sum = 0;
        uint32 cumulative = 0;
        uint32 count = camera_hit_grps[grp].count;
        uint32 rec = camera_hit_grps[grp].first;
        uint32 idx;
        if ((sint32)count > 0)
        {
            uint32 limit = camera_hit_grps[grp].count;
            idx = 0;
            do
            {
                uint32 signed_weight = (sint16)camera_hit_weights.cumulative[rec];
                uint32 weight = camera_hit_weights.cumulative[rec];
                sum += signed_weight;
                weight += cumulative;
                cumulative = (sint32)(sint16)weight;
                camera_hit_weights.cumulative[rec] = (uint16)weight;
                ++idx;
                ++rec;
            } while ((sint32)idx < (sint32)limit);
            count = camera_hit_grps[grp].count;
            rec = camera_hit_grps[grp].first;
        }
        if ((sint32)count > 0)
        {
            uint32 limit = camera_hit_grps[grp].count;
            idx = 0;
            do
            {
                uint32 numerator = (uint32)(sint16)camera_hit_weights.cumulative[rec] << 12;
                uint32 quotient;
                if (!sum)
                    quotient = (sint32)numerator < 0 ? 1 : 0xFFFFFFFF;
                else
                    quotient = ((sint32)numerator / (sint32)sum);
                camera_hit_weights.cumulative[rec] = (uint16)quotient;
                ++idx;
                ++rec;
            } while ((sint32)idx < (sint32)limit);
        }
    }
    camera_hit_weights.ready = 1;
    return 1;
}

static uint32 camera_choose_hit_track(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second)
{
    const ACTOR_IDENTITY *actor = first, *opponent = second;
    const CAMERA_HIT_RULE *entry;
    uint32 side, kind, active, row, choice, val, random_val;
    FUNCTION_MARKER(0x80067CEC, "SLUS_004.02");
    const ACTOR_COMBAT_STATE *combat_second = &actor_combat[(uint32)(second - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_first = &actor_combat[(uint32)(first - actor_identity)];
    if (combat_first->hit && combat_second->hit)
        return 0xFFFFFFFF;
    for (side = 0; side < 2; ++side)
    {
        if (actor_combat[(uint32)(actor - actor_identity)].hit)
        {
            active = 0;
            if (actor_combat[(uint32)(actor - actor_identity)].knocked_out)
                active = (sint16)actor_combat[(uint32)(actor - actor_identity)].damage_mag >= 28;
            kind = 3;
            if (!active)
            {
                kind = 2;
                if (!actor_combat[(uint32)(actor - actor_identity)].counter_hit)
                    kind = actor_combat[(uint32)(actor - actor_identity)].range_hit != 0;
            }
            entry = camera_hit_rules;
            for (row = 0; row < CAMERA_HIT_RULE_COUNT; ++row, ++entry)
            {
                if (kind != 3)
                {
                    sint32 actual = (sint16)actor_identity[(uint32)(opponent - actor_identity)].motion_character, expected = entry->character;
                    if (actual != expected)
                        continue;
                    actual = (sint16)actor_motion.control[(uint32)(opponent - actor_identity)].action;
                    expected = entry->action;
                    if (actual != expected)
                        continue;
                }
                val = (entry->selection - 300);
                random_val = (uint32)randPSX() & 0xFFF;
                choice = camera_hit_grps[val].first;
                val = (sint32)(sint16)camera_hit_weights.cumulative[choice];
                if ((sint32)val < (sint32)random_val)
                {
                    ++choice;
                    for (;;)
                    {
                        val = (sint32)(sint16)camera_hit_weights.cumulative[choice];
                        if ((sint32)val >= 4097)
                            return 0xFFFFFFFF;
                        ++choice;
                        if ((sint32)val >= (sint32)random_val)
                        {
                            --choice;
                            break;
                        }
                    }
                }
                const CAMERA_RETURN_TRACK *track = camera_hit_tracks[choice][kind];
                if (track->kind == -1)
                    return 0xFFFFFFFF;
                camera_state.return_track = track;
                const ACTOR_HIT_RESULT *hit_result = *camera_state.actor_hit_anchor[side];
                {
                    uint32 a = hit_result->pos.x, b = (uint32)hit_result->pos.y, c = (uint32)hit_result->pos.z;
                    camera_state.return_anchor.x = (a);
                    camera_state.return_anchor.y = (b);
                    camera_state.return_anchor.z = (c);
                }
                val = hit_result->anchor_extra;
                camera_state.return_anchor_extra = (val);
                return side;
            }
        }
        actor = second;
        opponent = first;
    }
    camera_state.return_track = NULL;
    return 0xFFFFFFFF;
}

uint32 camera_find_special_track_actor(void)
{
    FUNCTION_MARKER(0x80062B04, "SLUS_004.02");
    if ((sint16)actor_identity[0].motion_character == 4 && ((uint8)animation_record_field(actor_motion_animation_view(&actor_motion.playback[0].animation), flags)) == 83)
        return 0;
    if ((sint16)actor_identity[1].motion_character == 4 && ((uint8)animation_record_field(actor_motion_animation_view(&actor_motion.playback[1].animation), flags)) == 83)
        return 1;
    return 0xFFFFFFFF;
}

uint32 camera_apply_gte_origin(uint32 x, uint32 y, uint32 z)
{
    uint32 rotated_x;
    uint32 rotated_y;
    uint32 rotated_z;
    uint32 translation_x;
    uint32 translation_y;
    uint32 translation_z;
    uint32 result;
    MATRIX translation;
    FUNCTION_MARKER(0x8004ADC4, "SLUS_004.02");
    result = matrix_apply_long_software(&camera_state.matrix.data, x, y, z, &rotated_x, &rotated_y, &rotated_z);
    translation_x = (camera_state.matrix.data.t[0]);
    translation.t[0] = (rotated_x + translation_x);
    translation_y = (camera_state.matrix.data.t[1]);
    translation_z = (camera_state.matrix.data.t[2]);
    translation.t[1] = (rotated_y + translation_y);
    translation.t[2] = (rotated_z + translation_z);
    SetRotMatrix(&camera_state.matrix.data);
    SetTransMatrix(&translation);
    return result;
}

static void camera_clear_track_samples(void)
{
    FUNCTION_MARKER(0x800666E4, "SLUS_004.02");
    camera_state.track_samples = (POSE_CHANNEL_INPUT){0};
}

void camera_reset_pair_views(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second)
{
    FUNCTION_MARKER(0x8006307C, "SLUS_004.02");
    camera_reset();
    camera_init_view_cycle(first, second);
    camera_init_views(first, second);
    camera_clear_track_samples();
    camera_disable_approach_view();
}

void camera_setup_noop(void)
{
    FUNCTION_MARKER(0x80067258, "SLUS_004.02");
}

uint32 camera_divide(uint32 numerator, uint32 denominator)
{
    if (!denominator)
        return (sint32)numerator < 0 ? 1 : 0xFFFFFFFF;
    return ((sint64)(sint32)numerator / (sint32)denominator);
}

static uint32 camera_update_actor_action_track(uint32 camera, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 incoming_heading, uint32 incoming_result)
{
    uint32 kind;
    uint32 val;
    uint32 other;
    ACTOR_ANIMATION_REFERENCE animation;
    uint32 heading = incoming_heading;
    uint32 first_point;
    uint32 middle_point;
    uint32 last_point;
    uint32 x;
    uint32 z;
    uint32 first;
    uint32 second;
    uint32 result;
    sint32 angle;
    FUNCTION_MARKER(0x80066DFC, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_opponent = &actor_transform[(uint32)(opponent - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    if (camera)
    {
        camera_state.track_sample = (uint16)0;
        kind = camera_update_track(camera, NULL, 0);
        camera_update_track(0, &camera_state.track_frame, 0);
        angle = (sint16)transform_opponent->facing[0].heading;
        angle /= 16;
        switch (kind)
        {
            case 0:
            case 4:
                heading = 0x400 - (uint32)angle;
                break;
            case 1:
                heading = 0x800 - (uint32)angle;
                break;
            case 2:
                heading = 0 - (uint32)angle;
                break;
            case 3:
            case 5:
                heading = 0 - ((uint32)angle + 0x400);
                break;
        }
        camera_state.action_angle = (heading & 0xFFF);
        val = transform_opponent->pos[0];
        camera_state.anchor.x = (val);
        val = transform_opponent->pos[1];
        camera_state.anchor.y = (val);
        val = transform_opponent->pos[2];
        camera_state.anchor.z = (val);
    }
    else
    {
        animation = motion_playback_actor->animation;
        val = camera_state.track_animation_identity;
        if (actor_motion_animation_identity(&animation) != val && (sint16)motion_playback_actor->mode > 0 && ((uint8)animation_record_field(actor_motion_animation_view(&animation), flags)) != 37)
        {
            camera_state.track_animation_identity = actor_motion_animation_identity(&animation);
            animation = motion_playback_actor->animation;
            val = ((uint8)animation_record_field(actor_motion_animation_view(&animation), flags));
            if (val < 43)
            {
                first = actor_pose_root[(uint32)(actor - actor_identity)].half[10];
                second = actor_pose_root[(uint32)(actor - actor_identity)].half[14];
                first_point = first | (second << 16);
                first = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
                second = actor_pose_root[(uint32)(opponent - actor_identity)].word[5];
                val = first + second;
                x = ((sint32)val / 2);
                z = camera_state.track_frame.eye[2];
                first = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
                second = actor_pose_root[(uint32)(opponent - actor_identity)].word[7];
                other = camera_state.track_frame.eye[0];
                val = first + second;
                last_point = other | (z << 16);
                z = ((sint32)val / 2);
                middle_point = (x & 0xFFFF) | (z << 16);
                // Pass packed coordinates to the existing NormalClip ABI
                result = NormalClip((sint32)first_point, (sint32)middle_point, (sint32)last_point);
                camera_select_action(result >> 31, actor);
                return 0xFFFFFFFF;
            }
            val = camera_resolve_action_track(actor);
            camera_state.track_key = (val);
            result = camera_classify_track(val);
            val = camera_state.track_key;
            camera_state.track_kind = (sint16)result;
            camera_update_track(val, val ? NULL : (CAMERA_TRACK_FRAME *)work_unallocated_carry.bytes, 0);
            camera_update_track(0, &camera_state.track_frame, 0);
            camera_state.track_sample = (uint16)0;
        }
    }
    if (camera_state.track_kind < 0)
        return camera_update_action_track();
    camera_reset();
    return incoming_result;
}

ACTOR_AI_CHARACTER_CONFIG camera_actor_ai_config(uint32 character)
{
    ACTOR_AI_CHARACTER_CONFIG config;
    uint32 val;

    XASSERT(character >= 22 && character < 64);
    config = camera_actor_ai_configs[character - 22];
    switch (character)
    {
        case 23:
            val = camera_state.vertical_fit_offset;
            config.distance_values[0] = (uint16)val;
            config.distance_values[1] = (uint16)(val >> 16);
            break;
        case 48:
            config.distance_values[0] = camera_hit_weights.cumulative[0];
            break;
        case 49:
            config.distance_values[4] = camera_hit_weights.cumulative[1];
            break;
        case 51:
            config.distance_values[2] = camera_hit_weights.cumulative[2];
            break;
        case 53:
            config.distance_values[0] = camera_hit_weights.cumulative[3];
            break;
        case 54:
            config.distance_values[4] = camera_hit_weights.cumulative[4];
            break;
        case 56:
            val = camera_hit_weights.ready;
            config.distance_values[2] = (uint16)val;
            config.distance_values[3] = (uint16)(val >> 16);
            break;
        case 62:
            val = camera_state.intro_sequence;
            config.distance_values[2] = (uint16)val;
            config.distance_values[3] = (uint16)(val >> 16);
            break;
        default:
            break;
    }
    return config;
}

static CAMERA_TRACK_CHOICE_INPUT camera_track_choice_input(uint32 category, uint32 side)
{
    CAMERA_TRACK_CHOICE_INPUT input = {
        {NULL, 0, 0},
        category * 8, category < 43
    };

    if (!input.builtin)
    {
        uint32 address = actor_motion.banks[side].header->wire->sections[MOTION_RESOURCE_CAMERA_CHOICES] + ((category - 43) << 3) + 8;
        uint32 physical = address & 0x1FFFFFFFu;
        uint32 seg = address >> 29;

        input.bytes = work_resource_storage_input();
        input.byte_offset = (address & (PSX_DRAM_SIZE - 1u)) - (input.bytes.address & (PSX_DRAM_SIZE - 1u));
        if (!(physical < PSX_DRAM_SIZE || ((seg == 4 || seg == 5) && physical < 0x00800000u)))
            input.bytes.data = NULL;
    }
    return input;
}

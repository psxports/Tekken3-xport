#ifndef CAMERA_H
#define CAMERA_H

#include <stddef.h>

#include "xport.h"
#include "actor.h"
#include "actor_ai.h"
#include "actor_pose.h"
#include "psx.h"
#include "actor_contact.h"

enum
{
    CAMERA_HIT_CHOICE_COUNT = 5,
    CAMERA_HIT_GROUP_COUNT = 3,
    CAMERA_HIT_RULE_COUNT = 4
};

typedef struct CAMERA_HIT_WEIGHT_STATE
{
    uint16 cumulative[CAMERA_HIT_CHOICE_COUNT];
    uint32 ready;
} CAMERA_HIT_WEIGHT_STATE;

extern CAMERA_HIT_WEIGHT_STATE camera_hit_weights;
int camera_render_pose(VECTORF *angles, VECTORF *position);
extern const CAMERA_HIT_WEIGHT_STATE camera_hit_weight_defaults;
uint32 camera_prepare_hit_weights(void);

typedef struct CAMERA_TRACK_FRAME
{
    union
    {
        struct
        {
            uint16 eye[3];
            uint16 target[3];
        };

        uint16 coords[6];
    };

    uint16 depth;
    uint16 distance;
} CAMERA_TRACK_FRAME;

typedef char CAMERA_TRACK_FRAME_LAYOUT[(sizeof(CAMERA_TRACK_FRAME) == 16 && offsetof(CAMERA_TRACK_FRAME, eye) == 0 && offsetof(CAMERA_TRACK_FRAME, target) == 6 && offsetof(CAMERA_TRACK_FRAME, depth) == 12 && offsetof(CAMERA_TRACK_FRAME, distance) == 14) ? 1 : -1];

typedef struct CAMERA_ANCHOR
{
    sint32 x;
    sint32 y;
    sint32 z;
} CAMERA_ANCHOR;

typedef struct CAMERA_ACTOR_SAMPLE
{
    CAMERA_ANCHOR pos;
    sint32 side_key;
} CAMERA_ACTOR_SAMPLE;

typedef union CAMERA_VIEW
{
    struct
    {
        CAMERA_ANCHOR pos;
        sint32 pitch;
        sint32 yaw;
        sint32 distance;
    } data;

    uint32 word[6];
} CAMERA_VIEW;

typedef char CAMERA_VIEW_LAYOUT[(sizeof(((CAMERA_VIEW *)0)->data) == 6 * sizeof(uint32)) ? 1 : -1];

typedef struct CAMERA_TRACKING
{
    uint16 turn_phase;
    uint16 pos_changed;
    // Preserve the two reset-only words
    uint16 reset_word[2];
    uint16 turn_ticks;
    sint32 yaw_offset;
    sint32 yaw_vel;
    sint32 pitch_offset;
    sint32 pitch_target;
    sint32 pitch_vel;
    uint32 yaw_error;
    sint32 depth_vel;
    sint32 depth_offset;
    sint32 width_depth_offset;
} CAMERA_TRACKING;

typedef struct CAMERA_POSE
{
    struct
    {
        sint32 pitch;
        sint32 yaw;
        sint32 roll;
        CAMERA_ANCHOR pos;
    } data;
} CAMERA_POSE;

typedef union CAMERA_TRANSFORM
{
    struct
    {
        sint32 pitch;
        sint32 yaw;
        sint32 roll;
        uint32 private_word[2];
        CAMERA_ANCHOR pos;
        uint32 private_tail;
    } data;

    uint32 word[9];
} CAMERA_TRANSFORM;

typedef char CAMERA_TRANSFORM_LAYOUT[(sizeof(((CAMERA_TRANSFORM *)0)->data) == 9 * sizeof(uint32)) ? 1 : -1];

typedef union CAMERA_MATRIX
{
    uint32 word[8];
    MATRIX data;
} CAMERA_MATRIX;

typedef char CAMERA_MATRIX_LAYOUT[(sizeof(MATRIX) == 32 && offsetof(MATRIX, t) == 20 && sizeof(((MATRIX *)0)->m) == 18) ? 1 : -1];

typedef struct CAMERA_FOCUS
{
    CAMERA_ANCHOR eye;
    CAMERA_ANCHOR target;
    sint32 roll;
    uint32 reset_word;
} CAMERA_FOCUS;

typedef union CAMERA_RESULT_VIEW
{
    CAMERA_TRANSFORM transform;
    CONTACT_PAIR contact;
} CAMERA_RESULT_VIEW;

typedef char CAMERA_RESULT_VIEW_LAYOUT[(sizeof(CAMERA_RESULT_VIEW) == 36) ? 1 : -1];

typedef struct CAMERA_RETURN_TRACK
{
    sint16 kind;
    sint16 total_ticks;
    sint16 prepare_ticks;
    sint16 blend_ticks;
    uint32 start_radius;
    uint32 end_radius;
    sint16 pitch[4];
    sint16 yaw[4];
} CAMERA_RETURN_TRACK;

typedef char CAMERA_RETURN_TRACK_LAYOUT[(sizeof(CAMERA_RETURN_TRACK) == 32 && offsetof(CAMERA_RETURN_TRACK, total_ticks) == 2 && offsetof(CAMERA_RETURN_TRACK, prepare_ticks) == 4 && offsetof(CAMERA_RETURN_TRACK, blend_ticks) == 6 && offsetof(CAMERA_RETURN_TRACK, start_radius) == 8 && offsetof(CAMERA_RETURN_TRACK, end_radius) == 12 && offsetof(CAMERA_RETURN_TRACK, pitch) == 16 && offsetof(CAMERA_RETURN_TRACK, yaw) == 24) ? 1 : -1];

struct POSE_COMPRESSED_WORD;

typedef struct CAMERA_STATE
{
    const sint8 *shake_sample;
    uint16 blend_weight[5];
    uint16 prev_blend_weight[5];
    uint16 action_mode;
    uint16 manual_phase;
    uint32 manual_mode;
    uint32 manual_blink_ticks;
    CAMERA_TRANSFORM manual_view;
    uint16 enabled;
    uint16 intro_ticks;
    uint16 action_enabled;
    uint16 action_owner;
    const ACTOR_IDENTITY *result_actor;
    uint16 result_view_variant;
    CAMERA_RESULT_VIEW result_view[2];
    sint16 result_drift_vel[2];
    uint16 action_dir;
    uint16 action_phase;
    uint16 blend_ticks;
    uint16 blend_duration;
    uint16 tracked_actor;
    uint16 short_track;
    uint16 return_ticks;
    uint16 return_duration;
    uint16 track_reset;
    uint16 special_actor;
    uint32 track_key;
    sint16 track_kind;
    uint16 track_selection;
    uint32 vertical_fit_offset;
    uint32 track_animation_identity;
    uint32 action_offset;
    uint32 action_angle;
    POSE_CHANNEL_INPUT track_samples;
    uint16 track_len;
    uint16 track_sample;
    CAMERA_TRACK_FRAME track_frame;
    uint16 mirror_track;
    sint16 focal_distance;
    sint16 min_focal_distance;
    sint16 max_focal_distance;
    uint16 use_fixed_distance;
    uint16 track_policy;
    CAMERA_ANCHOR anchor;
    uint8 sequence_mode;
    uint8 sequence_next;
    uint16 sequence_ticks;
    const CAMERA_RETURN_TRACK *return_track;
    uint32 return_anchor_extra;
    const ACTOR_HIT_RESULT *const *actor_hit_anchor[3];
    CAMERA_ANCHOR return_anchor;
    CAMERA_VIEW view[5];
    CAMERA_TRACKING tracking[5];
    CAMERA_ACTOR_SAMPLE actor_sample[5];
    CAMERA_ANCHOR anchor_cache[2];
    uint16 anchor_ticks;
    uint32 start_mode;
    uint32 start_tick;
    sint32 start_heading;
    uint16 cycle_idx;
    uint16 cycle_phase;
    uint32 approach_distance;
    uint8 approach_side;
    uint8 approach_enabled;
    uint8 approach_reset;
    sint16 approach_yaw;
    sint16 approach_pitch;
    sint16 approach_yaw_offset;
    sint16 approach_yaw_target;
    uint32 cycle_ticks;
    sint32 orbit_pitch;
    uint32 orbit_yaw;
    sint32 orbit_yaw_vel;
    CAMERA_FOCUS finish_focus;
    sint32 finish_height_offset;
    sint32 finish_yaw_jitter;
    CAMERA_MATRIX matrix;
    CAMERA_MATRIX render_matrix[2];
    CAMERA_MATRIX stage_shear;
    CAMERA_POSE transform;
    CAMERA_VIEW intro_base;
    sint16 intro_duration;
    sint16 intro_pattern;
    uint8 finish_transform_active;
    uint32 debug_line_ready;
    uint32 intro_sequence;
} CAMERA_STATE;

extern CAMERA_STATE camera_state;
#if USE_NET
const CAMERA_RETURN_TRACK *camera_return_by_index(uint32 index);
#endif

void camera_update(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 *presentation_phase, uint32 incoming_result);

void camera_stop_shake(void);
uint32 camera_start_shake(uint32 idx);
void camera_update_shake(void);

uint32 camera_reset_manual(void);
uint32 camera_reset(void);

uint32 camera_update_sequence(uint32 mode, uint32 category, uint32 side);

void camera_write_view(sint32 x, sint32 y, sint32 z, sint32 pitch, sint32 yaw, sint32 distance, uint32 idx);
void camera_apply_view(uint32 idx);
void camera_init_views(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
void camera_init_view_cycle(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
void camera_init_intro(uint32 advance, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);

uint32 camera_update_approach_view(void);
uint32 camera_init_approach_view(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second);
void camera_disable_approach_view(void);

uint32 camera_build_matrix(const CAMERA_POSE *transform, MATRIX *matrix);
uint32 camera_publish_transform(const CAMERA_TRANSFORM *transform);

void camera_init_finish_view(const ACTOR_IDENTITY *actor, uint32 health);

void camera_init_stage_shear(uint32 idx);
uint32 camera_publish_render_matrices(void);

uint32 camera_find_special_track_actor(void);

uint32 camera_apply_gte_origin(uint32 x, uint32 y, uint32 z);

void camera_reset_pair_views(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second);

void camera_setup_noop(void);

uint32 camera_divide(uint32 numerator, uint32 denominator);

ACTOR_AI_CHARACTER_CONFIG camera_actor_ai_config(uint32 character);

#endif
